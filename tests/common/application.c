/*
 * Copyright (C) 2019,2020 by Sukchan Lee <acetcom@gmail.com>
 *
 * This file is part of Open5GS.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "test-config-private.h"
#include "test-common.h"

#if !defined(_WIN32)
#include <signal.h>
#include <sys/wait.h>
#endif

static void run(int argc, const char *const argv[],
        const char *name, void (*init)(const char * const argv[]))
{
    int rv;
    bool user_config;

    /* '-f sample-XXXX.conf -e error' is always added */
    const char *argv_out[argc+5], *new_argv[argc+5];
    int argc_out;

    static char conf_file[OGS_MAX_FILEPATH_LEN];
    
    user_config = false;
    for (argc_out = 0; argc_out < argc; argc_out++) {
        if (strcmp("-c", argv[argc_out]) == 0) {
            user_config = true; 
        }
        argv_out[argc_out] = argv[argc_out];
    }
    argv_out[argc_out] = NULL;

    if (!user_config) {
        /* buildroot/configs/XXX-conf.yaml */
        ogs_snprintf(conf_file, sizeof conf_file, "%s%s",
            MESON_BUILD_ROOT OGS_DIR_SEPARATOR_S
            "configs" OGS_DIR_SEPARATOR_S, name);
        argv_out[argc_out++] = "-c";
        argv_out[argc_out++] = conf_file;
        argv_out[argc_out] = NULL;
    }

    /* buildroot/src/open5gs-main */
    argv_out[0] = MESON_BUILD_ROOT OGS_DIR_SEPARATOR_S 
            "src" OGS_DIR_SEPARATOR_S "open5gs-main";

    rv = abts_main(argc_out, argv_out, new_argv);
    ogs_assert(rv == OGS_OK);

    (*init)(new_argv);
}

void test_app_run(int argc, const char *const argv[],
        const char *name, void (*init)(const char * const argv[]))
{
    int rv;

    run(argc, argv, name, init);

    rv = ogs_app_parse_local_conf("test");
    ogs_assert(rv == OGS_OK);

    test_context_init();

    rv = test_context_parse_config();
    ogs_assert(rv == OGS_OK);
}

#define MAX_CHILD_PROCESS               32
#define OGS_ARG_MAX                     256

static ogs_proc_t process[MAX_CHILD_PROCESS];
static int process_num = 0;

#if !defined(_WIN32)
/*
 * A failed assertion aborts the test without running its atexit() handler,
 * and a timeout (SIGTERM from meson) does the same.  The NFs it started
 * would keep running and keep their addresses, and every test after it
 * would fail to start its own.  Stop them before the test process dies.
 *
 * Only async-signal-safe calls.  The child_main() threads still reap the
 * children: waitid(WNOWAIT) only looks.
 *
 * A child is registered in two steps, a slot and then its pid after fork().
 * The thread doing it blocks the signals meanwhile, and the handler waits
 * for registrations in progress, so it sees every child.  Once cleanup has
 * started, no new child is started.
 */
#define CHILD_EXIT_WAIT_MSEC            5000
#define CHILD_REGISTER_WAIT_MSEC        1000
#define CHILD_EXIT_POLL_MSEC            100

static int terminating = 0;
static int registering = 0;

static void cleanup_signals(sigset_t *set)
{
    sigemptyset(set);
    sigaddset(set, SIGABRT);
    sigaddset(set, SIGTERM);
    sigaddset(set, SIGINT);
}

/* The NF must not start with the signals blocked */
static void fork_child_unblock(void)
{
    sigset_t set;

    cleanup_signals(&set);
    sigprocmask(SIG_UNBLOCK, &set, NULL);
}

static bool child_registration_begin(sigset_t *old)
{
    sigset_t set;

    cleanup_signals(&set);
    pthread_sigmask(SIG_BLOCK, &set, old);
    __sync_fetch_and_add(&registering, 1);
    if (__sync_fetch_and_add(&terminating, 0)) {
        __sync_fetch_and_sub(&registering, 1);
        pthread_sigmask(SIG_SETMASK, old, NULL);
        return false;
    }
    return true;
}

static void child_registration_end(sigset_t *old)
{
    __sync_fetch_and_sub(&registering, 1);
    pthread_sigmask(SIG_SETMASK, old, NULL);
}

static bool child_running(pid_t pid)
{
    siginfo_t info;

    memset(&info, 0, sizeof(info));
    if (waitid(P_PID, pid, &info, WEXITED|WNOHANG|WNOWAIT) == -1)
        return false;   /* Already reaped */
    return info.si_pid == 0;
}

static int children_running(void)
{
    int i, n = 0;

    for (i = 0; i < process_num && i < MAX_CHILD_PROCESS; i++)
        if (process[i].child > 0 && child_running(process[i].child))
            n++;
    return n;
}

static void signal_children(int sig)
{
    int i;

    for (i = 0; i < process_num && i < MAX_CHILD_PROCESS; i++)
        if (process[i].child > 0 && child_running(process[i].child))
            kill(process[i].child, sig);
}

static void terminate_children_and_die(int sig)
{
    struct timespec poll = { 0, CHILD_EXIT_POLL_MSEC * 1000000L };
    int waited;

    /* Cleanup is running in another thread, and will end the test */
    if (__sync_lock_test_and_set(&terminating, 1))
        for (;;)
            pause();

    for (waited = 0; waited < CHILD_REGISTER_WAIT_MSEC &&
            __sync_fetch_and_add(&registering, 0);
            waited += CHILD_EXIT_POLL_MSEC)
        nanosleep(&poll, NULL);

    signal_children(SIGTERM);
    for (waited = 0; waited < CHILD_EXIT_WAIT_MSEC &&
            children_running(); waited += CHILD_EXIT_POLL_MSEC)
        nanosleep(&poll, NULL);
    signal_children(SIGKILL);

    signal(sig, SIG_DFL);
    raise(sig);
}

static void child_cleanup_install(void)
{
    static bool installed = false;
    struct sigaction sa;

    if (installed)
        return;
    installed = true;

    pthread_atfork(NULL, NULL, fork_child_unblock);

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = terminate_children_and_die;
    cleanup_signals(&sa.sa_mask);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
}
#endif

static void child_main(void *data)
{
    thread_data_t *thread_data = data;
    const char **commandLine = thread_data->commandLine;
    ogs_proc_t *current = NULL;
    FILE *out = NULL;
    char buf[OGS_HUGE_LEN];
    int ret = 0, out_return_code = 0, slot;
#if !defined(_WIN32)
    sigset_t old;

    if (!child_registration_begin(&old))
        return;     /* The test is going down */
    slot = __sync_fetch_and_add(&process_num, 1);
#else
    slot = process_num++;
#endif

    if (slot >= MAX_CHILD_PROCESS) {
        ogs_fatal("Process limit reached");
        ogs_assert_if_reached();
    }
    current = &process[slot];

    // get name and index of NF into the process.
    current->nf_name =  ogs_strdup(thread_data->nf_name);
    current->index = thread_data->index;

    ret = ogs_proc_create(commandLine,
            ogs_proc_option_combined_stdout_stderr|
            ogs_proc_option_inherit_environment,
            current);
#if !defined(_WIN32)
    child_registration_end(&old);
#endif
    ogs_assert(ret == 0);
    out = ogs_proc_stdout(current);
    ogs_assert(out);

    while(fgets(buf, OGS_HUGE_LEN, out)) {
        printf("%s", buf);
    }

    ret = ogs_proc_join(current, &out_return_code);
    ogs_assert(ret == 0);
    ogs_assert(out_return_code == 0);

    ret = ogs_proc_destroy(current);
    ogs_assert(ret == 0);
}

ogs_thread_t *test_child_create(const char *name, int index, const char *const argv[])
{
    ogs_thread_t *child = NULL;
    thread_data_t thread_data;

    const char *commandLine[OGS_ARG_MAX];
    int i = 0;
    char command[OGS_MAX_FILEPATH_LEN];

    memset(&thread_data, 0, sizeof(thread_data));

#if !defined(_WIN32)
    child_cleanup_install();
#endif

    while(argv[i] && i < 32) {
        commandLine[i] = argv[i];
        i++;
    }
    commandLine[i] = NULL;

    /* buildroot/src/mme/open5gs-mmed */
    ogs_snprintf(command, sizeof command, "%s%s%s%sd",
            MESON_BUILD_ROOT OGS_DIR_SEPARATOR_S "src" OGS_DIR_SEPARATOR_S,
            name, OGS_DIR_SEPARATOR_S "open5gs-", name);
    commandLine[0] = command;

    thread_data.commandLine = commandLine;
    thread_data.nf_name = name;
    thread_data.index = index;

    child = ogs_thread_create(child_main, &thread_data);

    ogs_msleep(50);

    return child;
}

void test_child_terminate(void)
{
    int i;
    ogs_proc_t *current = NULL;
    for (i = 0; i < process_num; i++) {
        current = &process[i];

        if (current->stdin_file != 0 &&  current->child != 0) {
            ogs_proc_terminate(current);
        }
    }
}

void test_child_terminate_with_name(const char *name, int index)
{
    int i;
    ogs_proc_t *current = NULL;
    for (i = 0; i < process_num; i++) {
        current = &process[i];

        if (!strcmp(current->nf_name, name) &&
                current->index == index &&
                current->stdin_file != 0 &&
                current->child != 0) {
                ogs_proc_terminate(current);
                break;
        }
    }
}