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

#if !defined(OGS_APP_INSIDE) && !defined(OGS_APP_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_APP_SANDBOX_H
#define OGS_APP_SANDBOX_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Restrict the calling process with Landlock (Linux) when the
 * configuration has `global.sandbox: landlock`. Must be called before
 * the process creates any thread, since only the calling thread and
 * threads created after it are restricted.
 *
 * `section` is the NF's own configuration section (e.g. "amf"); files
 * named there and in `global` are allowed, other NFs' sections are not.
 *
 * Returns OGS_OK when the sandbox is disabled or was applied,
 * OGS_ERROR otherwise (the caller must not continue).
 */
int ogs_app_sandbox_apply(const char *section);

#ifdef __cplusplus
}
#endif

#endif /* OGS_APP_SANDBOX_H */
