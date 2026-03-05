#ifndef COMMANDLINE_H
#define COMMANDLINE_H

class CommandLineArgs {
public:
    CommandLineArgs(int argc, char **argv);

    // Returns true if an argument exactly matches the flag (case-insensitive).
    bool hasFlag(const char *flag) const;

private:
    int m_argc;
    char **m_argv;

    static bool equalsIgnoreCase(const char *a, const char *b);
};

#endif
