/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <unistd.h>
#include "uart3.h"
#include <sys/stat.h>

/* newlib file-descriptor stubs; this bare-metal image has no filesystem. */
int _close(int file) { (void)file; return -1; }
int _fstat(int file, struct stat *st) { (void)file; st->st_mode = S_IFCHR; return 0; }
int _isatty(int file) { (void)file; return 1; }
int _lseek(int file, int ptr, int dir) { (void)file; (void)ptr; (void)dir; return 0; }
int _read(int file, char *ptr, int len) { (void)file; (void)ptr; (void)len; return 0; }

/* Retarget stdout and stderr to USART3, using CRLF for terminal output. */
int _write(int fd, const char *ptr, int len)
{
    if (fd != STDOUT_FILENO && fd != STDERR_FILENO) {
        errno = EBADF;
        return -1;
    }
    for (int i = 0; i < len; i++) {
        if (ptr[i] == '\n')
            Uart3_SendChar('\r');            // terminals expect CRLF
        Uart3_SendChar(ptr[i]);
    }
    return len;
}
