/*
 * Copyright (C) 2026 by Robson Pereira <robsonapwork@gmail.com>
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

/*
 * Optional Landlock filesystem sandbox (global.sandbox: landlock).
 *
 * Applied once per process, after the configuration has been read and
 * before any NF thread is created. From then on the process can only
 * open the files it still needs: the files named in the configuration
 * (TLS keys and certificates, the home network keys, freeDiameter
 * configuration and extensions), its log file directory, a short list
 * of read-only system files (shared libraries, name resolution, time
 * zones, CA certificates) and a few devices (/dev/null, /dev/urandom,
 * /dev/net/tun). Everything else on the filesystem, including other
 * NFs' keys, the subscriber database files and executing programs,
 * becomes inaccessible. The restriction is enforced by the kernel and
 * inherited by all threads created afterwards.
 *
 * Sockets (SBI, NGAP/S1AP, PFCP, GTP, Diameter, MongoDB) are not
 * affected: Landlock's filesystem rules don't apply to them.
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE     /* syscall(2), O_PATH */
#endif

#include "ogs-app.h"

#if HAVE_LINUX_LANDLOCK_H

#include <fcntl.h>
#include <unistd.h>
#include <linux/landlock.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <yaml.h>

#ifndef O_PATH
#define OGS_SANDBOX_OPEN_FLAGS (O_RDONLY | O_CLOEXEC | O_NOCTTY | O_NONBLOCK)
#else
#define OGS_SANDBOX_OPEN_FLAGS (O_PATH | O_CLOEXEC)
#endif

#ifndef LANDLOCK_ACCESS_FS_REFER
#define LANDLOCK_ACCESS_FS_REFER        (1ULL << 13)
#endif
#ifndef LANDLOCK_ACCESS_FS_TRUNCATE
#define LANDLOCK_ACCESS_FS_TRUNCATE     (1ULL << 14)
#endif
#ifndef LANDLOCK_ACCESS_FS_IOCTL_DEV
#define LANDLOCK_ACCESS_FS_IOCTL_DEV    (1ULL << 15)
#endif

#define FS_FILE_RIGHTS \
    (LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_WRITE_FILE | \
     LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_TRUNCATE | \
     LANDLOCK_ACCESS_FS_IOCTL_DEV)

typedef enum {
    SANDBOX_READ,       /* read files (and list directories) */
    SANDBOX_WRITE,      /* also create, write, truncate and remove files */
    SANDBOX_DEVICE,     /* read, write and ioctl a device node */
} sandbox_access_e;

static int sandbox_abi;
static uint64_t sandbox_handled;

static uint64_t handled_rights(int abi)
{
    uint64_t rights =
        LANDLOCK_ACCESS_FS_EXECUTE |
        LANDLOCK_ACCESS_FS_WRITE_FILE |
        LANDLOCK_ACCESS_FS_READ_FILE |
        LANDLOCK_ACCESS_FS_READ_DIR |
        LANDLOCK_ACCESS_FS_REMOVE_DIR |
        LANDLOCK_ACCESS_FS_REMOVE_FILE |
        LANDLOCK_ACCESS_FS_MAKE_CHAR |
        LANDLOCK_ACCESS_FS_MAKE_DIR |
        LANDLOCK_ACCESS_FS_MAKE_REG |
        LANDLOCK_ACCESS_FS_MAKE_SOCK |
        LANDLOCK_ACCESS_FS_MAKE_FIFO |
        LANDLOCK_ACCESS_FS_MAKE_BLOCK |
        LANDLOCK_ACCESS_FS_MAKE_SYM;

    if (abi >= 2)
        rights |= LANDLOCK_ACCESS_FS_REFER;
    if (abi >= 3)
        rights |= LANDLOCK_ACCESS_FS_TRUNCATE;
    if (abi >= 5)
        rights |= LANDLOCK_ACCESS_FS_IOCTL_DEV;

    return rights;
}

static uint64_t access_rights(sandbox_access_e access, bool is_dir)
{
    uint64_t rights = 0;

    switch (access) {
    case SANDBOX_READ:
        rights = LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR;
        break;
    case SANDBOX_WRITE:
        rights = LANDLOCK_ACCESS_FS_READ_FILE |
            LANDLOCK_ACCESS_FS_READ_DIR |
            LANDLOCK_ACCESS_FS_WRITE_FILE |
            LANDLOCK_ACCESS_FS_TRUNCATE |
            LANDLOCK_ACCESS_FS_MAKE_REG |
            LANDLOCK_ACCESS_FS_REMOVE_FILE;
        break;
    case SANDBOX_DEVICE:
        rights = LANDLOCK_ACCESS_FS_READ_FILE |
            LANDLOCK_ACCESS_FS_WRITE_FILE |
            LANDLOCK_ACCESS_FS_IOCTL_DEV;
        break;
    default:
        ogs_assert_if_reached();
    }

    if (!is_dir)
        rights &= FS_FILE_RIGHTS;

    return rights & sandbox_handled;
}

/*
 * Add one path. A path that doesn't exist is skipped: most entries of the
 * fixed list are optional, and a missing configured file makes the NF fail
 * on its own with a clearer message than ours.
 */
static int add_path(int ruleset_fd, const char *path, sandbox_access_e access)
{
    struct landlock_path_beneath_attr attr;
    struct stat st;
    int fd, rv, err;

    ogs_assert(path);

    fd = open(path, OGS_SANDBOX_OPEN_FLAGS);
    if (fd < 0) {
        if (errno == ENOENT || errno == ENOTDIR) {
            ogs_debug("sandbox: skipping missing path '%s'", path);
            return OGS_OK;
        }
        ogs_error("sandbox: cannot open '%s': %s", path, strerror(errno));
        return OGS_ERROR;
    }
    if (fstat(fd, &st) < 0) {
        ogs_error("sandbox: cannot stat '%s': %s", path, strerror(errno));
        close(fd);
        return OGS_ERROR;
    }

    memset(&attr, 0, sizeof(attr));
    attr.parent_fd = fd;
    attr.allowed_access = access_rights(access, S_ISDIR(st.st_mode));

    rv = syscall(SYS_landlock_add_rule, ruleset_fd,
            LANDLOCK_RULE_PATH_BENEATH, &attr, 0);
    err = errno;
    close(fd);
    if (rv < 0) {
        ogs_error("sandbox: cannot add rule for '%s': %s",
                path, strerror(err));
        return OGS_ERROR;
    }

    ogs_debug("sandbox: allow %s '%s'",
            access == SANDBOX_READ ? "read" :
            access == SANDBOX_WRITE ? "write" : "device", path);
    return OGS_OK;
}

/* Allow the directory that contains `path` (e.g. for log rotation). */
static int add_parent_dir(
        int ruleset_fd, const char *path, sandbox_access_e access)
{
    char *dir;
    char *slash;
    int rv;

    dir = ogs_strdup(path);
    ogs_assert(dir);
    slash = strrchr(dir, '/');
    if (!slash) {
        ogs_free(dir);
        dir = ogs_strdup(".");
        ogs_assert(dir);
    } else if (slash == dir) {
        slash[1] = '\0';
    } else {
        *slash = '\0';
    }

    rv = add_path(ruleset_fd, dir, access);
    ogs_free(dir);
    return rv;
}

/*
 * freeDiameter configuration files name further files: TLS_Cred, TLS_CA,
 * TLS_CRL, TLS_DH_File and LoadExtension. Allow every quoted absolute
 * path in the file for reading.
 */
static int add_freediameter_conf(int ruleset_fd, const char *conf)
{
    FILE *file;
    char line[1024];
    int rv = OGS_OK;

    rv = add_path(ruleset_fd, conf, SANDBOX_READ);
    if (rv != OGS_OK)
        return rv;

    file = fopen(conf, "r");
    if (!file)
        return OGS_OK;  /* freeDiameter reports it */

    while (rv == OGS_OK && fgets(line, sizeof(line), file)) {
        char *p = line;

        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '#')
            continue;

        while ((p = strchr(p, '"')) != NULL) {
            char *end = strchr(p + 1, '"');
            if (!end)
                break;
            *end = '\0';
            if (p[1] == '/')
                rv = add_path(ruleset_fd, p + 1, SANDBOX_READ);
            p = end + 1;
            if (rv != OGS_OK)
                break;
        }
    }

    fclose(file);
    return rv;
}

static int add_config_file(int ruleset_fd, const char *k, const char *v)
{
    if (!v || v[0] != '/')
        return OGS_OK;

    if (!strcmp(k, "private_key") || !strcmp(k, "cert") ||
        !strcmp(k, "cacert") || !strcmp(k, "key") ||
        !strcmp(k, "module"))
        return add_path(ruleset_fd, v, SANDBOX_READ);
    if (!strcmp(k, "sslkeylogfile"))
        return add_parent_dir(ruleset_fd, v, SANDBOX_WRITE);
    if (!strcmp(k, "freeDiameter"))
        return add_freediameter_conf(ruleset_fd, v);

    return OGS_OK;
}

/* Allow the files named anywhere below `node`. */
static int add_config_node(
        int ruleset_fd, yaml_document_t *document, yaml_node_t *node,
        int depth)
{
    yaml_node_pair_t *pair;
    yaml_node_item_t *item;
    int rv;

    if (!node || depth > 32)
        return OGS_OK;

    switch (node->type) {
    case YAML_MAPPING_NODE:
        for (pair = node->data.mapping.pairs.start;
                pair < node->data.mapping.pairs.top; pair++) {
            yaml_node_t *key = yaml_document_get_node(document, pair->key);
            yaml_node_t *value =
                yaml_document_get_node(document, pair->value);

            if (!key || !value || key->type != YAML_SCALAR_NODE)
                continue;

            if (value->type == YAML_SCALAR_NODE)
                rv = add_config_file(ruleset_fd,
                        (const char *)key->data.scalar.value,
                        (const char *)value->data.scalar.value);
            else
                rv = add_config_node(ruleset_fd, document, value, depth + 1);
            if (rv != OGS_OK)
                return rv;
        }
        break;
    case YAML_SEQUENCE_NODE:
        for (item = node->data.sequence.items.start;
                item < node->data.sequence.items.top; item++) {
            rv = add_config_node(ruleset_fd, document,
                    yaml_document_get_node(document, *item), depth + 1);
            if (rv != OGS_OK)
                return rv;
        }
        break;
    default:
        break;
    }

    return OGS_OK;
}

/*
 * Allow the files named in the `global` section and in this NF's own
 * section of the configuration (e.g. `amf:`). Sections of other NFs are
 * skipped, so that NFs sharing one configuration file can't read each
 * other's keys. This also covers the NF section, which is only parsed
 * after the sandbox is applied.
 */
static int add_config_files(int ruleset_fd, const char *section)
{
    yaml_document_t *document = ogs_app()->document;
    yaml_node_t *root;
    yaml_node_pair_t *pair;
    int rv;

    if (!document)
        return OGS_OK;
    root = yaml_document_get_root_node(document);
    if (!root || root->type != YAML_MAPPING_NODE)
        return OGS_OK;

    for (pair = root->data.mapping.pairs.start;
            pair < root->data.mapping.pairs.top; pair++) {
        yaml_node_t *key = yaml_document_get_node(document, pair->key);
        const char *k;

        if (!key || key->type != YAML_SCALAR_NODE)
            continue;
        k = (const char *)key->data.scalar.value;
        if (strcmp(k, "global") && (!section || strcmp(k, section)))
            continue;

        rv = add_config_node(ruleset_fd, document,
                yaml_document_get_node(document, pair->value), 0);
        if (rv != OGS_OK)
            return rv;
    }

    return OGS_OK;
}

static const char *const system_read_paths[] = {
    /* Shared libraries loaded later (NSS modules, gconv, extensions) */
    "/lib", "/lib64", "/usr/lib", "/usr/lib64", "/usr/local/lib",
    "/etc/ld.so.cache",
    /* Name and service resolution */
    "/etc/hosts", "/etc/resolv.conf", "/etc/nsswitch.conf",
    "/etc/host.conf", "/etc/gai.conf", "/etc/services", "/etc/protocols",
    /* Time zones */
    "/etc/localtime", "/usr/share/zoneinfo",
    /* CA certificates (TLS, MongoDB) */
    "/etc/ssl/certs", "/usr/share/ca-certificates",
    /* CPU count and system limits */
    "/sys/devices/system/cpu", "/proc/sys/kernel",
    /* Random numbers when getrandom(2) is not available */
    "/dev/urandom", "/dev/random",
    NULL
};

static int build_ruleset(int ruleset_fd, const char *section)
{
    int i, rv;

    for (i = 0; system_read_paths[i]; i++) {
        rv = add_path(ruleset_fd, system_read_paths[i], SANDBOX_READ);
        if (rv != OGS_OK) return rv;
    }

    rv = add_path(ruleset_fd, "/dev/null", SANDBOX_DEVICE);
    if (rv != OGS_OK) return rv;
    rv = add_path(ruleset_fd, "/dev/net/tun", SANDBOX_DEVICE);
    if (rv != OGS_OK) return rv;

    if (ogs_app()->file) {
        rv = add_path(ruleset_fd, ogs_app()->file, SANDBOX_READ);
        if (rv != OGS_OK) return rv;
    }

    /* The whole log directory, so the file can be reopened on SIGHUP
     * after rotation. */
    if (ogs_app()->logger.file) {
        rv = add_parent_dir(ruleset_fd, ogs_app()->logger.file, SANDBOX_WRITE);
        if (rv != OGS_OK) return rv;
    }

    return add_config_files(ruleset_fd, section);
}

int ogs_app_sandbox_apply(const char *section)
{
    struct landlock_ruleset_attr ruleset_attr;
    int ruleset_fd, rv;

    if (ogs_global_conf()->sandbox != OGS_SANDBOX_LANDLOCK)
        return OGS_OK;

    sandbox_abi = syscall(SYS_landlock_create_ruleset,
            NULL, 0, LANDLOCK_CREATE_RULESET_VERSION);
    if (sandbox_abi < 1) {
        ogs_error("sandbox: Landlock is not available in this kernel (%s); "
                "remove `sandbox: landlock` or enable Landlock",
                strerror(errno));
        return OGS_ERROR;
    }
    sandbox_handled = handled_rights(sandbox_abi);

    memset(&ruleset_attr, 0, sizeof(ruleset_attr));
    ruleset_attr.handled_access_fs = sandbox_handled;

    ruleset_fd = syscall(SYS_landlock_create_ruleset,
            &ruleset_attr, sizeof(ruleset_attr), 0);
    if (ruleset_fd < 0) {
        ogs_error("sandbox: cannot create Landlock ruleset: %s",
                strerror(errno));
        return OGS_ERROR;
    }

    rv = build_ruleset(ruleset_fd, section);
    if (rv != OGS_OK) {
        close(ruleset_fd);
        return rv;
    }

    if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) < 0) {
        ogs_error("sandbox: cannot set no_new_privs: %s", strerror(errno));
        close(ruleset_fd);
        return OGS_ERROR;
    }
    if (syscall(SYS_landlock_restrict_self, ruleset_fd, 0) < 0) {
        ogs_error("sandbox: cannot restrict the process: %s",
                strerror(errno));
        close(ruleset_fd);
        return OGS_ERROR;
    }
    close(ruleset_fd);

    ogs_info("Landlock sandbox enabled (ABI %d)", sandbox_abi);
    return OGS_OK;
}

#else /* HAVE_LINUX_LANDLOCK_H */

int ogs_app_sandbox_apply(const char *section)
{
    if (ogs_global_conf()->sandbox != OGS_SANDBOX_LANDLOCK)
        return OGS_OK;

    ogs_error("sandbox: Landlock is not supported on this platform; "
            "remove `sandbox: landlock`");
    return OGS_ERROR;
}

#endif /* HAVE_LINUX_LANDLOCK_H */
