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
 * qnx80_resmgr_official_example.c -- control example (no expected finding)
 *
 * Provenance.  This file was written from scratch for QX-PROBE in December
 * 2026.  It contains no code copied from the QNX documentation.  It replaces
 * an earlier file that adapted the example of the iofunc_func_init() page;
 * the file name is kept so that existing links and scripts keep working.
 *
 * What it shows.  The QNX SDP 8.0 reference pages describe, in words, one
 * way to build the dispatch tables of a resource manager: fill them with
 * the POSIX-layer defaults (iofunc_func_init()), then replace the handlers
 * you need.  This program follows that pattern with its own names:
 *
 *   - the I/O table is called "sample_io", not "io_funcs": the checker must
 *     find a dispatch table whatever its name (rule QX001);
 *   - only the read handler is replaced, through the member ".read" that
 *     <sys/resmgr.h> of the SDP 8.0 declares;
 *   - the read handler starts with the iofunc_read_verify() gate (QX004);
 *   - the mount point is absolute (QX005) and the program has a message
 *     loop that calls the handlers (QX006, QX007).
 *
 * What the checker reports on this file: nothing actionable (0 ERROR,
 * 0 WARN).  This version uses the same QNX calls as the earlier file, which
 * built with qcc -Vgcc_ntox86_64 -Werror on 24 November 2026; this exact
 * version was rebuilt with qcc -Vgcc_ntox86_64 -Werror on 9 December 2026
 * (logs in proofs/build-2026-12/).
 *
 * QNX SDP 8.0 reference pages (BlackBerry; not part of this repository):
 *   iofunc_func_init()   https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html
 *   resmgr_io_funcs_t()  https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_io_funcs_t.html
 *   iofunc_read_verify() https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html
 *
 * QNX is a trademark of BlackBerry Limited.  QX-PROBE is not affiliated with
 * or endorsed by BlackBerry.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/dispatch.h>
#include <sys/resmgr.h>

static resmgr_connect_funcs_t sample_connect;
static resmgr_io_funcs_t      sample_io;
static iofunc_attr_t          sample_attr;

/* Every read returns the same status byte. */
static char sample_status = '1';

static int sample_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *ocb)
{
    int rc = iofunc_read_verify(ctp, msg, ocb, NULL);

    if (rc != EOK) {
        return rc;          /* access refused: reply with the error */
    }

    _IO_SET_READ_NBYTES(ctp, 1);
    SETIOV(ctp->iov, &sample_status, 1);
    return _RESMGR_NPARTS(1);
}

static int fail(const char *what)
{
    fprintf(stderr, "qx-probe-sample: %s failed\n", what);
    return EXIT_FAILURE;
}

int main(void)
{
    resmgr_attr_t       rattr;
    dispatch_t         *dpp;
    dispatch_context_t *ctp;

    iofunc_attr_init(&sample_attr, S_IFNAM | 0666, 0, 0);

    /* Defaults first, then the one handler this program provides. */
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &sample_connect,
                     _RESMGR_IO_NFUNCS, &sample_io);
    sample_io.read = sample_read;

    dpp = dispatch_create();
    if (dpp == NULL) {
        return fail("dispatch_create");
    }

    memset(&rattr, 0, sizeof rattr);
    rattr.nparts_max = 1;   /* sample_read replies with one part */

    if (resmgr_attach(dpp, &rattr, "/dev/qxprobe-official", _FTYPE_ANY, 0,
                      &sample_connect, &sample_io, &sample_attr) == -1) {
        return fail("resmgr_attach");
    }

    ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL) {
        return fail("dispatch_context_alloc");
    }

    for (;;) {
        ctp = dispatch_block(ctp);
        if (ctp == NULL) {
            return fail("dispatch_block");
        }
        dispatch_handler(ctp);
    }
}
