/*
 * Copyright (C) 2026 eos
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The map's network request for eos-wifi-policy, as stock asks for Wi-Fi with a network request
 * (WearWifiMediator ON_NETWORK_REQUEST: Wi-Fi comes on while an app needs a network the phone link
 * does not give). It replaces the policy's look for the process name every 2 s (p-conn WO-3).
 *
 * While the map runs it holds a shared flock on /run/eos-wifi-policy/requests/map and announces each
 * change with the system-bus signal org.asteroidos.eos.WifiPolicy.RequestsChanged (path
 * /org/asteroidos/eos/WifiPolicy). The policy counts a request only while someone holds its lock, so a
 * map that is killed or crashes holds nothing: the kernel drops the lock with the process.
 *
 * Plain POSIX, no Qt: tests/wifirequest builds it on the host. EOS_WIFI_REQUESTS and EOS_WIFI_DBUS_SEND
 * point the folder and the signal's sender elsewhere (tests only).
 */
#pragma once

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

namespace WifiRequest {

// the signal, sent by dbus-send through a double fork: no zombie, nothing to wait for. execv, not a PATH
// search: the child of a threaded process may only make async-signal-safe calls before the exec
inline void announce()
{
    const char *bin = getenv("EOS_WIFI_DBUS_SEND");
    if (!bin || !*bin)
        bin = "/usr/bin/dbus-send";
    char *const argv[] = {const_cast<char *>(bin), const_cast<char *>("--system"),
                          const_cast<char *>("--type=signal"),
                          const_cast<char *>("/org/asteroidos/eos/WifiPolicy"),
                          const_cast<char *>("org.asteroidos.eos.WifiPolicy.RequestsChanged"), nullptr};
    const pid_t p = fork();
    if (p == 0) {
        if (fork() == 0) {
            const int n = open("/dev/null", O_RDWR);
            if (n >= 0) {
                dup2(n, 0);
                dup2(n, 1);
                dup2(n, 2);
            }
            execv(bin, argv);
            _exit(127);
        }
        _exit(0);
    }
    if (p > 0)
        waitpid(p, nullptr, 0);
}

// take NAME: the request is held from now on (the descriptor; -1: no policy folder, nothing held).
// O_CLOEXEC: a child (the signal's sender) must not keep the lock alive
inline int take(const char *name)
{
    const char *dir = getenv("EOS_WIFI_REQUESTS");
    if (!dir || !*dir)
        dir = "/run/eos-wifi-policy/requests";
    char path[256];
    const int n = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (n < 0 || n >= int(sizeof path))
        return -1;
    const int fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0)
        return -1;
    if (flock(fd, LOCK_SH) != 0) {
        close(fd);
        return -1;
    }
    announce();
    return fd;
}

// drop: the request ends (a descriptor from take; -1 does nothing)
inline void drop(int fd)
{
    if (fd < 0)
        return;
    close(fd);
    announce();
}

} // namespace WifiRequest
