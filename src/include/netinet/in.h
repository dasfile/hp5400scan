/* SPDX-License-Identifier: GPL-2.0-or-later
 * Compatibility shim: SANE hp5400 uses htons/htonl from netinet/in.h.
 * On Windows these live in winsock2.h.
 */
#ifndef HP5400_NETINET_IN_SHIM_H
#define HP5400_NETINET_IN_SHIM_H

#ifdef _WIN32
#include <winsock2.h>
#else
#include <netinet/in.h>
#endif

#endif /* HP5400_NETINET_IN_SHIM_H */
