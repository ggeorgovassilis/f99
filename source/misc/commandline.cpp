#include "commandline.h"

CommandLineArgs::CommandLineArgs(int argc, char **argv)
    : m_argc(argc), m_argv(argv) {}

bool CommandLineArgs::equalsIgnoreCase(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        char ca = *a;
        char cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + ('a' - 'A'));
        if (ca != cb) return false;
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

bool CommandLineArgs::hasFlag(const char *flag) const {
    if (!flag) return false;
    for (int i = 1; i < m_argc; i++) {
        if (equalsIgnoreCase(m_argv[i], flag)) {
            return true;
        }
    }
    return false;
}
