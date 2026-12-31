/*
 * MIT License
 *
 * Copyright (c) 2026 kujo-ren
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "makekit.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
    #define STR_EQ(a, b) (_stricmp((a), (b)) == 0)
    #else
    #include <strings.h>
    #define STR_EQ(a, b) (strcasecmp((a), (b)) == 0)
#endif

static void print_usage(void) {
    printf("Make Kit (mk)\n");
    printf("  mk -v, --version    show version\n");
    printf("  mk -h, --help       show this help\n");
    printf("  mk update           download and install the latest release\n");
    printf("  mk                  build using ./mkfile\n");
    printf("  mk clean            clean build/ (or dist/)\n");
    printf("  mk kit list         list available project templates\n");
    printf("  mk <language> kit <name>  create a project from a template\n");
    printf("  languages: C, C++, Python, C#, Rust\n");
}

static const char *kit_language_dir(const char *language) {
    if (STR_EQ(language, "C")) {
        return "c";
    }
    if (STR_EQ(language, "C++") || STR_EQ(language, "cpp") || STR_EQ(language, "cxx")) {
        return "cpp";
    }
    if (STR_EQ(language, "Python") || STR_EQ(language, "py")) {
        return "python";
    }
    if (STR_EQ(language, "C#") || STR_EQ(language, "csharp") || STR_EQ(language, "cs")) {
        return "csharp";
    }
    if (STR_EQ(language, "Rust") || STR_EQ(language, "rs")) {
        return "rust";
    }
    return NULL;
}

static void print_kit_languages(void) {
    printf("Available project templates:\n");
    printf("  C       (C)\n");
    printf("  C++     (C++, cpp, cxx)\n");
    printf("  Python  (Python, py)\n");
    printf("  C#      (C#, csharp, cs)\n");
    printf("  Rust    (Rust, rs)\n");
}

int main(int argc, char ** argv) {
    MkFile mk;

    if (argc == 2 && (STR_EQ(argv[1], "-v") || STR_EQ(argv[1], "--version"))) {
        printf("Make-Kit %s\n", MK_VERSION);
        return 0;
    }

    if (argc == 2 && (STR_EQ(argv[1], "-h") || STR_EQ(argv[1], "--help"))) {
        print_usage();
        return 0;
    }

    if (argc == 2 && STR_EQ(argv[1], "update")) {
        return update_makekit();
    }

    if (argc == 3 && STR_EQ(argv[1], "kit") && STR_EQ(argv[2], "list")) {
        print_kit_languages();
        return 0;
    }

    if (argc == 4 && STR_EQ(argv[2], "kit")) {
        const char *lang_dir = kit_language_dir(argv[1]);
        if (lang_dir == NULL) {
            fprintf(stderr, "error: unsupported kit language '%s'\n", argv[1]);
            print_kit_languages();
            return 1;
        }
        return create_kit_project(lang_dir, argv[3]);
    }

    //mk:Build処理
    if (argc == 1) {
        if (parse_mkfile("mkfile", &mk) != 0) {
            return 1;
        }
        if (run_clean(&mk) != 0){
            return 1;
        }
        return run_build(&mk);
    }

    //mk:クリーン処理
    if (argc == 2 && STR_EQ(argv[1], "clean")) {
        if (parse_mkfile("mkfile", &mk) != 0){
            return 1;
        }
        return run_clean(&mk);
    }
    print_usage();
    return 1;
}
