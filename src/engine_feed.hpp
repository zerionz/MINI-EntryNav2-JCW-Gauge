// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#ifndef JCW_ENGINE_FEED_HPP
#define JCW_ENGINE_FEED_HPP
#include "jcw_draw.hpp"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

namespace ga {
namespace feed {
struct Data {
    double value[jcw::kEngineSignalCount];
    bool ok[jcw::kEngineSignalCount];
    Data() { memset(this, 0, sizeof(*this)); }
};

inline bool request(const char *command, char *out, size_t cap, int timeout_ms = 20) {
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return false;
    struct sockaddr_un addr; memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    const char *path = "/tmp/mini_stats.sock";
    if (strlen(path) >= sizeof(addr.sun_path)) { close(fd); return false; }
    strcpy(addr.sun_path, path);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    int rc = connect(fd, (const struct sockaddr *)&addr, sizeof(addr));
    if (rc < 0 && errno != EINPROGRESS) { close(fd); return false; }
    struct pollfd p; p.fd = fd; p.events = POLLOUT; p.revents = 0;
    if (poll(&p, 1, timeout_ms) <= 0 || !(p.revents & POLLOUT)) { close(fd); return false; }
    int err = 0; socklen_t errlen = sizeof(err);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &errlen) != 0 || err) { close(fd); return false; }
    size_t sent = 0, length = strlen(command);
    while (sent < length) {
        ssize_t n = send(fd, command + sent, length - sent, MSG_NOSIGNAL);
        if (n <= 0) { close(fd); return false; }
        sent += (size_t)n;
    }
    p.events = POLLIN; p.revents = 0;
    if (poll(&p, 1, timeout_ms) <= 0 || !(p.revents & POLLIN)) { close(fd); return false; }
    size_t used = 0;
    for (;;) {
        ssize_t n = read(fd, out + used, cap - used - 1);
        if (n > 0) {
            used += (size_t)n;
            if (used + 1 >= cap) break;
            continue;
        }
        if (n == 0) break;
        if (errno == EINTR) continue;
        if (errno != EAGAIN && errno != EWOULDBLOCK) break;
        p.events = POLLIN; p.revents = 0;
        if (poll(&p, 1, timeout_ms) <= 0) break;
    }
    close(fd);
    out[used] = '\0';
    return used > 0;
}

inline bool parse(const char *text, Data &data) {
    Data result;
    const char *prefix = "OK ENGINE_FEED V=1 POLLING=1 MOCK=0 MOST=1\n";
    if (strncmp(text, prefix, strlen(prefix)) != 0)
        return false;
    const char *keys[jcw::kEngineSignalCount] = {
        "BOOST_BAR", "IAT_C", "OIL_PRESS_BAR", "BATTERY_V", "RAIL_BAR",
        "LAMBDA", "AFR", "TIMING_DEG", "STFT_PCT", "LTFT_PCT",
        "MAF_GPS", "LOAD_PCT", "RON"
    };
    const double low[jcw::kEngineSignalCount] = {-1.5,-40,0,8,0,0.5,7,-50,-100,-100,0,0,70};
    const double high[jcw::kEngineSignalCount] = {4,180,12,18,400,2,30,70,100,100,1000,200,110};
    for (int i = 0; i < jcw::kEngineSignalCount; ++i) {
        char pattern[32]; snprintf(pattern, sizeof pattern, "\n%s=", keys[i]);
        const char *line = strstr(text, pattern);
        if (!line) continue;
        line += strlen(pattern);
        char *end = NULL;
        double value = strtod(line, &end);
        if (end == line || *end != ',' || !(value >= low[i] && value <= high[i])) continue;
        char *ageEnd = NULL;
        unsigned long age = strtoul(end + 1, &ageEnd, 10);
        unsigned long maxAge = i == jcw::kRon ? 120000ul : 5000ul;
        if (ageEnd == end + 1 || *ageEnd != '\n' || age > maxAge) continue;
        result.value[i] = value; result.ok[i] = true;
    }
    data = result;
    return true;
}
} // namespace feed
} // namespace ga
#endif
