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

#ifndef MAKEKIT_H
#define MAKEKIT_H

#include <stddef.h>
#define MK_VERSION "0.1.0"
#define MK_MAX_LINE 1024
#define MK_MAX_CMD 1024
#define MK_MAX_CMDS 64
#define MK_MAX_KEEP 64
#define MK_MAX_PATH 512

typedef enum {
    CMD_ALL = 0,
    CMD_PWS,
    CMD_BASH
} MkCmdKind;

typedef struct {
    MkCmdKind kind;
    char text[MK_MAX_CMD];
} MkCmd;

typedef struct {
    char keep[MK_MAX_KEEP][MK_MAX_PATH];
    int  keep_count;
    MkCmd cmds[MK_MAX_CMDS];
    int  cmd_count;
} MkFile;

//parser.c
int parse_mkfile(const char *path, MkFile *out);

//runner.c
int run_clean(const MkFile *mk);
int run_build(const MkFile *mk);

// kit.c
int get_exe_dir(char *buf, size_t size);
int create_kit_project(const char *lang_dir, const char *project_name);
int update_makekit(void);

#endif 
