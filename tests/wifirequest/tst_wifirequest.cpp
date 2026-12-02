/*
 * Copyright (C) 2026 eos
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * tst_wifirequest NAME HOLD_MS: takes the request NAME (src/wifirequest.h), prints "held" or "none",
 * keeps it HOLD_MS milliseconds, drops it. Driven by run.sh.
 */
#include "../../src/wifirequest.h"

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    const int fd = WifiRequest::take(argv[1]);
    printf("%s\n", fd >= 0 ? "held" : "none");
    fflush(stdout);
    usleep(useconds_t(atoi(argv[2])) * 1000);
    WifiRequest::drop(fd);
    return 0;
}
