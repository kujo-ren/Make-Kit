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
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
  #include <windows.h>
  #include <direct.h>
  #define PATH_SEP '\\'
#else
  #include <dirent.h>
  #include <sys/stat.h>
  #include <unistd.h>
  #define PATH_SEP '/'
#endif

/* パス末尾のスラッシュ/バックスラッシュを削り、区切り文字を '/' に揃えて比較用にする */
static void normalize_rel_path(const char *src, char *dst, size_t size) {
    size_t i = 0;
    size_t j = 0;
    while (src[i] != '\0' && j + 1 < size) {
        char c = src[i];
        if (c == '\\') {
            c = '/';
        }
        /* 先頭の "./" は削る */
        if (j == 0 && c == '.' && (src[i + 1] == '/' || src[i + 1] == '\\')) {
            i += 2;
            continue;
        }
        dst[j++] = c;
        i++;
    }
    dst[j] = '\0';

    while (j > 0 && dst[j - 1] == '/') {
        dst[--j] = '\0';
    }
}

/* target_rel（例: "build/assets/img.png" や "build/config.json"）が保護対象か判定 */
static int is_kept(const MkFile *mk, const char *target_rel) {
    char norm_target[MK_MAX_PATH];
    char norm_keep[MK_MAX_PATH];
    size_t klen;
    int i;

    normalize_rel_path(target_rel, norm_target, sizeof(norm_target));
    if (norm_target[0] == '\0') {
        return 0;
    }

    for (i = 0; i < mk->keep_count; i++) {
        normalize_rel_path(mk->keep[i], norm_keep, sizeof(norm_keep));
        if (norm_keep[0] == '\0') {
            continue;
        }
        /* 完全一致 */
        if (strcmp(norm_target, norm_keep) == 0) {
            return 1;
        }
        /* norm_keep がディレクトリ指定だった場合、配下や同名ディレクトリも保護 */
        klen = strlen(norm_keep);
        if (strncmp(norm_target, norm_keep, klen) == 0 && norm_target[klen] == '/') {
            return 1;
        }
    }
    return 0;
}

#ifdef _WIN32

static int path_exists_dir(const char *path) {
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

/* dir_path 配下を再帰削除する。keep_root == 1 なら dir_path 自体は消さない */
static int remove_tree_win(const char *dir_path, const MkFile *mk, int keep_root) {
    char pattern[MK_MAX_PATH];
    WIN32_FIND_DATAA ffd;
    HANDLE hFind;
    int rc = 0;

    if (!path_exists_dir(dir_path)) {
        return 0;
    }

    if (!keep_root && is_kept(mk, dir_path)) {
        return 0;
    }

    snprintf(pattern, sizeof(pattern), "%s\\*", dir_path);
    hFind = FindFirstFileA(pattern, &ffd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return 0;
    }

    do {
        char child_path[MK_MAX_PATH];
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) {
            continue;
        }
        snprintf(child_path, sizeof(child_path), "%s\\%s", dir_path, ffd.cFileName);

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (is_kept(mk, child_path)) {
                continue;
            }
            if (remove_tree_win(child_path, mk, 0) != 0) {
                rc = -1;
            }
            if (!RemoveDirectoryA(child_path)) {
                /* 保護ファイルを残した親ディレクトリは消せなくても致命エラーにしない */
            }
        } else {
            if (is_kept(mk, child_path)) {
                continue;
            }
            SetFileAttributesA(child_path, FILE_ATTRIBUTE_NORMAL);
            if (!DeleteFileA(child_path)) {
                fprintf(stderr, "warning: failed to remove %s\n", child_path);
                rc = -1;
            }
        }
    } while (FindNextFileA(hFind, &ffd) != 0);

    FindClose(hFind);
    return rc;
}

#else /* POSIX (Linux / macOS) */

static int path_exists_dir(const char *path) {
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static int remove_tree_posix(const char *dir_path, const MkFile *mk, int keep_root) {
    DIR *d = opendir(dir_path);
    struct dirent *ent;
    int rc = 0;

    if (!path_exists_dir(dir_path)) {
        return 0;
    }
    if (!keep_root && is_kept(mk, dir_path)) {
        return 0;
    }
    if (d == NULL) {
        return 0;
    }

    while ((ent = readdir(d)) != NULL) {
        char child_path[MK_MAX_PATH];
        struct stat st;

        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        snprintf(child_path, sizeof(child_path), "%s/%s", dir_path, ent->d_name);

        if (lstat(child_path, &st) != 0) {
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            if (is_kept(mk, child_path)) {
                continue;
            }
            if (remove_tree_posix(child_path, mk, 0) != 0) {
                rc = -1;
            }
            rmdir(child_path);
        } else {
            if (is_kept(mk, child_path)) {
                continue;
            }
            if (unlink(child_path) != 0) {
                fprintf(stderr, "warning: failed to remove %s\n", child_path);
                rc = -1;
            }
        }
    }

    closedir(d);
    return rc;
}

#endif

int run_clean(const MkFile *mk) {
    const char *target_dir = NULL;

    if (path_exists_dir("build")) {
        target_dir = "build";
    } else if (path_exists_dir("dist")) {
        target_dir = "dist";
    } else {
        return 0;
    }

#ifdef _WIN32
    return remove_tree_win(target_dir, mk, 1);
#else
    return remove_tree_posix(target_dir, mk, 1);
#endif
}

/* 文字列内の '"' を '\"' にエスケープ */
static void escape_double_quotes(const char *src, char *dst, size_t size) {
    size_t i = 0;
    size_t j = 0;
    while (src[i] != '\0' && j + 2 < size) {
        if (src[i] == '"') {
            dst[j++] = '\\';
            dst[j++] = '"';
        } else {
            dst[j++] = src[i];
        }
        i++;
    }
    dst[j] = '\0';
}

static int exec_single_cmd(const MkCmd *cmd) {
    char escaped[MK_MAX_CMD * 2];
    char wrapped[MK_MAX_CMD * 2 + 128];
    int status = 0;

#ifdef _WIN32
    if (cmd->kind == CMD_BASH) {
        return 0;
    }
    escape_double_quotes(cmd->text, escaped, sizeof(escaped));
    if (cmd->kind == CMD_PWS) {
        snprintf(wrapped, sizeof(wrapped),
                 "powershell.exe -NoProfile -Command \"%s\"", escaped);
    } else {
        snprintf(wrapped, sizeof(wrapped), "cmd.exe /C \"%s\"", escaped);
    }
    printf("[mk] %s\n", cmd->text);
    fflush(stdout);
    status = system(wrapped);
    return (status == 0) ? 0 : -1;
#else
    if (cmd->kind == CMD_PWS) {
        return 0;
    }
#ifdef __APPLE__
    if (cmd->kind == CMD_BASH) {
        fprintf(stderr, "warning: macOS is not officially supported; running bash command as fallback\n");
    }
#endif
    escape_double_quotes(cmd->text, escaped, sizeof(escaped));
    snprintf(wrapped, sizeof(wrapped), "/bin/sh -c \"%s\"", escaped);
    printf("[mk] %s\n", cmd->text);
    fflush(stdout);
    status = system(wrapped);
    if (status == -1) {
        return -1;
    }
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
#endif
}

static const char *calc_rank(double sec) {
    if (sec < 1.0)  return "S";
    if (sec < 3.0)  return "A";
    if (sec < 10.0) return "B";
    return "C";
}

int run_build(const MkFile *mk) {
    clock_t start = clock();
    double elapsed;
    int i;

    for (i = 0; i < mk->cmd_count; i++) {
        if (exec_single_cmd(&mk->cmds[i]) != 0) {
            fprintf(stderr, "[mk] build failed at command #%d\n", i + 1);
            printf("\a");
            fflush(stdout);
            return 1;
        }
    }

    elapsed = (double)(clock() - start) / (double)CLOCKS_PER_SEC;
    printf("[mk] done in %.2fs | rank: %s\a\n", elapsed, calc_rank(elapsed));
    fflush(stdout);
    return 0;
}
