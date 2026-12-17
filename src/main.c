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
    printf("  mk                  build using ./mkfile\n");
    printf("  mk clean            clean build/ (or dist/)\n");
    printf("  mk C kit <name>     create C project from kit/c\n");
    printf("  mk C++ kit <name>   create C++ project from kit/cpp\n");
}

int main(int argc, char ** argv) {
    MkFile mk;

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
    /* mk C kit <name> Cのテンプレ処理
    * あとmk C++ kit <name>
    * のC++のテンプレ処理をやる
    */
    if (argc == 4 && STR_EQ(argv[2], "kit")) {
        if (STR_EQ(argv[1], "C")) {
            return create_kit_project("c", argv[3]);
        }
        if (STR_EQ(argv[1], "C++") || STR_EQ(argv[1], "cpp")) {
            return create_kit_project("cpp", argv[3]);
        }
    }
    print_usage();
    return 1;
}
