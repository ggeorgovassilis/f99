#ifndef TEST_COMMANDLINE_H
#define TEST_COMMANDLINE_H

#include <string.h>
#include "test_framework.h"
#include "../source/misc/commandline.h"

void test_commandline_parsing() {
    printf("Test: CommandLineArgs... ");

    // Setup fake args
    char arg0[] = "f99.exe";
    char arg1[] = "-debug";
    char arg2[] = "/FULLSCREEN"; 
    char arg3[] = "/demo";
    char arg4[] = "other";
    
    char* argv[] = { arg0, arg1, arg2, arg3, arg4 };
    int argc = 5;

    CommandLineArgs args(argc, argv);

    // Test case insensitive exact match
    TEST_ASSERT(args.hasFlag("-debug"));
    TEST_ASSERT(args.hasFlag("-DEBUG"));
    TEST_ASSERT(args.hasFlag("/fullscreen"));
    TEST_ASSERT(args.hasFlag("/FULLSCREEN"));
    TEST_ASSERT(args.hasFlag("/demo"));
    TEST_ASSERT(args.hasFlag("/DEMO"));
    
    // Test non-existent
    TEST_ASSERT(!args.hasFlag("-nosound"));
    
    // Test partial match (should fail)
    TEST_ASSERT(!args.hasFlag("-deb"));
    
    printf("Done\n");
}

static void test_commandline_edge_cases() {
    printf("Test: CommandLineArgs edge cases... ");

    // argc=1 => loop never runs.
    {
        char arg0[] = "f99.exe";
        char *argv[] = { arg0 };
        CommandLineArgs args(1, argv);
        TEST_ASSERT(!args.hasFlag("-debug"));
    }

    // null flag => false
    {
        char arg0[] = "f99.exe";
        char arg1[] = "-debug";
        char *argv[] = { arg0, arg1 };
        CommandLineArgs args(2, argv);
        TEST_ASSERT(!args.hasFlag(0));
    }

    // null argv entry should be safely ignored by equalsIgnoreCase.
    {
        char arg0[] = "f99.exe";
        char *argv[] = { arg0, 0 };
        CommandLineArgs args(2, argv);
        TEST_ASSERT(!args.hasFlag("-debug"));
    }

    printf("Done\n");
}

void run_commandline_tests() {
    test_commandline_parsing();
    test_commandline_edge_cases();
}

#endif
