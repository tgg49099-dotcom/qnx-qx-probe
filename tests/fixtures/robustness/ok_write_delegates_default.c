/*
 * Copyright (c) 2026 QX-PROBE contributors.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * ok_write_delegates_default.c
 *
 * Analyzer test input written for QX-PROBE; it reuses the names of the snippet below.
 *
 * Source: iofunc_func_init() — "Fill a connect and I/O function table with the
 * POSIX-layer defaults":
 *
 *     iofunc_func_init (_RESMGR_CONNECT_NFUNCS, &my_connect_functions,
 *                       _RESMGR_IO_NFUNCS, &my_io_functions);
 *     / At this point, the defaults have been filled in.
 *     You may now override some of the default functions with functions that
 *     you have written: /
 *     my_io_functions.io_read = my_io_read;
 *
 * This file exercises two things the checker ignored before cycle 156:
 *   1. the table name: here "my_io_functions", not "io_funcs";
 *   2. the member name: here "io_read", written as in the documentation snippet,
 *      while the resmgr_io_funcs_t() structure declares "read".
 *
 * What the checker reports on this file: NOTHING.  No actionable finding
 * (0 ERROR, 0 WARN).  Host-side test input only: the '.io_read' spelling follows
 * the documentation snippet; qcc of SDP 8.0 expects the member 'read'.
 *
 * Official QNX SDP 8.0 sources:
 *   iofunc_func_init()   https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html
 *   resmgr_io_funcs_t()  https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_io_funcs_t.html
 *   iofunc_read_verify() https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* ROBUSTNESS VARIANT (v7): a write handler that delegates to iofunc_write_default(), which calls iofunc_write_verify() itself (QNX 8.0 page iofunc_write_default()). */

#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/resmgr.h>

static resmgr_connect_funcs_t my_connect_functions;
static resmgr_io_funcs_t my_io_functions;
static iofunc_attr_t attr;

static unsigned long writes;

static int my_io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int status;
    char value = 'x';

    if ((status = iofunc_read_verify(ctp, msg, ocb, NULL)) != EOK)
        return status;

    _IO_SET_READ_NBYTES(ctp, 1);
    SETIOV(ctp->iov, &value, 1);
    return _RESMGR_NPARTS(1);
}

static int my_io_write(resmgr_context_t *ctp, io_write_t *msg, RESMGR_OCB_T *ocb)
{
    writes++;
    return iofunc_write_default(ctp, msg, ocb);
}

int main(void)
{
    dispatch_t         *dpp;
    dispatch_context_t *ctp;
    resmgr_attr_t       resmgr_attr;
    int                 id;

    dpp = dispatch_create();
    if (dpp == NULL) {
        fprintf(stderr, "qx-probe-official: unable to create dispatch handle\n");
        return EXIT_FAILURE;
    }

    memset(&resmgr_attr, 0, sizeof resmgr_attr);
    resmgr_attr.nparts_max  = 1;

    /* The POSIX defaults ... */
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &my_connect_functions,
                     _RESMGR_IO_NFUNCS, &my_io_functions);

    /* ... then the override, written as in the documentation snippet. */
    my_io_functions.io_read = my_io_read;
    my_io_functions.io_write = my_io_write;

    iofunc_attr_init(&attr, S_IFNAM | 0666, 0, 0);

    id = resmgr_attach(dpp, &resmgr_attr, "/dev/qxprobe-official",
                       _FTYPE_ANY, 0, &my_connect_functions, &my_io_functions, &attr);
    if (id == -1) {
        fprintf(stderr, "qx-probe-official: unable to attach name\n");
        return EXIT_FAILURE;
    }

    ctp = dispatch_context_alloc(dpp);
    while (1) {
        if ((ctp = dispatch_block(ctp)) == NULL) {
            fprintf(stderr, "qx-probe-official: block error\n");
            return EXIT_FAILURE;
        }
        dispatch_handler(ctp);
    }
    return EXIT_SUCCESS;
}
