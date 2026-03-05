#include "statcounters.h"
#include <string.h>
#include <assert.h>
#include "../misc/vscodequirks.h"
StatCounters g_stats;

StatCounters::StatCounters() { resetAll(); }

void StatCounters::resetAll() {
    for (int i = 0; i < (int)COUNTER_COUNT; ++i) {
        m_values[i] = 0;
    }
}

void StatCounters::inc(CounterId id) { add(id, 1); }

void StatCounters::add(CounterId id, unsigned int delta) {
    assert((int)id >= 0 && (int)id < (int)COUNTER_COUNT);
    m_values[(int)id] += delta;
}

unsigned int StatCounters::get(CounterId id) const {
    assert((int)id >= 0 && (int)id < (int)COUNTER_COUNT);
    return m_values[(int)id];
}

static char *appendLiteral(char *p, char *end, const char *s) {
    while (*s && p < end) {
        *p++ = *s++;
    }
    return p;
}

static char *appendUnsigned(char *p, char *end, unsigned int v) {
    // Convert to decimal without sprintf.
    char tmp[10];
    int len = 0;

    if (v == 0) {
        if (p < end)
            *p++ = '0';
        return p;
    }

    while (v != 0 && len < (int)sizeof(tmp)) {
        tmp[len++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (len-- > 0 && p < end) {
        *p++ = tmp[len];
    }
    return p;
}

void StatCounters::cullStats(char *out, unsigned int outSize) const {
    if (out == 0 || outSize == 0) {
        return;
    }

    char *p = out;
    char *end = out + (outSize - 1); // reserve space for NUL

    p = appendLiteral(p, end, "Culls: Dist=");
    p = appendUnsigned(p, end, getCullDist());
    p = appendLiteral(p, end, " Dot=");
    p = appendUnsigned(p, end, getCullDot());

    *p = '\0';
}

void StatCounters::spatialGridStats(char *out, unsigned int outSize) const {
    if (out == 0 || outSize == 0) {
        return;
    }

    char *p = out;
    char *end = out + (outSize - 1); // reserve space for NUL
    *p = '\0';
}

void StatCounters::incCullDist() { inc(CULL_DIST); }
void StatCounters::incCullDot() { inc(CULL_DOT); }

unsigned int StatCounters::getCullDist() const { return get(CULL_DIST); }
unsigned int StatCounters::getCullDot() const { return get(CULL_DOT); }