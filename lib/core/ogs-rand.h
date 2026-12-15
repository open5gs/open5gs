/*
 * Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>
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

#if !defined(OGS_CORE_INSIDE) && !defined(OGS_CORE_COMPILATION)
#error "This header cannot be included directly."
#endif

#ifndef OGS_RAND_H
#define OGS_RAND_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Draws exactly buflen octets from the system random source, asking
 * again for whatever a short read left behind. If the source fails
 * or makes no progress, the process terminates so that a caller never
 * sees a partially filled buffer.
 */
void ogs_random(void *buf, size_t buflen);
uint32_t ogs_random32(void);

#ifdef __cplusplus
}
#endif

#endif /* OGS_RAND_H */
