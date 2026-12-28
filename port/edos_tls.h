// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <sys/types.h>
#include <stdint.h>
#include "edos_syscall.h"

#ifdef __cplusplus
extern "C" {
#endif

// Send one request and receive until the authenticated peer closes TLS.
// Returns bytes received, or -1 with errno. No terminator is appended.
ssize_t edos_tls_exchange(const char *host, uint16_t port,
                          const void *request, size_t length,
                          void *response, size_t capacity);

// Follow up to five HTTPS redirects. Capacity includes HTTP framing.
// Returns decoded body size or -1. Status is optional and zero before HTTP.
ssize_t edos_https_get(const char *url, void *response, size_t capacity, int *status);
#ifdef __cplusplus
}
#endif
