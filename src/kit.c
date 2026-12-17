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

#ifdef _WIN32
  #include <windows.h>
  #include <direct.h>
  #define MK_SEP '\\'
#else
  #include <dirent.h>
  #include <sys/stat.h>
  #include <unistd.h>
  #define MK_SEP '/'
  #ifdef __APPLE__
    #include <mach-o/dyld.h>
  #endif
#endif

static const char *resolve_author(void) {
    const char *env_author = getenv("MK_AUTHOR");
    if (env_author != NULL && env_author[0] != '\0') {
        return env_author;
    }
#ifdef _WIN32
    env_author = getenv("USERNAME");
#else
    env_author = getenv("USER");
#endif
    if (env_author != NULL && env_author[0] != '\0') {
        return env_author;
    }
    return "Your Name";
}

int get_exe_dir(char *buf, size_t size) {
    char exe_path[MK_MAX_PATH];
    char *last_sep;

    if (buf == NULL || size == 0) {
        return -1;
    }

#ifdef _WIN32
    DWORD len = GetModuleFileNameA(NULL, exe_path, (DWORD)sizeof(exe_path));
    if (len == 0 || len >= sizeof(exe_path)) {
        return -1;
    }
#elif defined(__APPLE__)
    uint32_t cap = (uint32_t)sizeof(exe_path);
    if (_NSGetExecutablePath(exe_path, &cap) != 0) {
        return -1;
    }
#else
    ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
    if (len <= 0 || (size_t)len >= sizeof(exe_path)) {
        return -1;
    }
    exe_path[len] = '\0';
#endif

    last_sep = strrchr(exe_path, '/');
#ifdef _WIN32
    {
        char *last_bs = strrchr(exe_path, '\\');
        if (last_bs != NULL && (last_sep == NULL || last_bs > last_sep)) {
            last_sep = last_bs;
        }
    }
#endif
    if (last_sep == NULL) {
        snprintf(buf, size, ".");
    } else {
        *last_sep = '\0';
        snprintf(buf, size, "%s", exe_path);
    }
    return 0;
}

static int ensure_dir(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    if (attr != INVALID_FILE_ATTRIBUTES) {
        return (attr & FILE_ATTRIBUTE_DIRECTORY) ? 0 : -1;
    }
    if (_mkdir(path) == 0) {
        return 0;
    }
    return -1;
#else
    struct stat st;
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode) ? 0 : -1;
    }
    if (mkdir(path, 0755) == 0) {
        return 0;
    }
    return -1;
#endif
}

static int dir_exists(const char *path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0);
#else
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
#endif
}

static int copy_single_file(const char *src_path, const char *dst_path) {
    FILE *in = fopen(src_path, "rb");
    FILE *out;
    unsigned char buf[4096];
    size_t n;

    if (in == NULL) {
        perror(src_path);
        return -1;
    }

    out = fopen(dst_path, "wb");
    if (out == NULL) {
        perror(dst_path);
        fclose(in);
        return -1;
    }

    while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            perror(dst_path);
            fclose(in);
            fclose(out);
            return -1;
        }
    }

    fclose(in);
    fclose(out);
    return 0;
}

static int copy_dir_recursive(const char *src_dir, const char *dst_dir) {
    if (ensure_dir(dst_dir) != 0) {
        fprintf(stderr, "error: failed to create directory %s\n", dst_dir);
        return -1;
    }

#ifdef _WIN32
    char pattern[MK_MAX_PATH];
    WIN32_FIND_DATAA ffd;
    HANDLE hFind;

    snprintf(pattern, sizeof(pattern), "%s\\*", src_dir);
    hFind = FindFirstFileA(pattern, &ffd);
    if (hFind == INVALID_HANDLE_VALUE) {
        fprintf(stderr, "error: failed to open template dir %s\n", src_dir);
        return -1;
    }

    do {
        char next_src[MK_MAX_PATH];
        char next_dst[MK_MAX_PATH];
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) {
            continue;
        }
        snprintf(next_src, sizeof(next_src), "%s\\%s", src_dir, ffd.cFileName);
        snprintf(next_dst, sizeof(next_dst), "%s\\%s", dst_dir, ffd.cFileName);

        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (copy_dir_recursive(next_src, next_dst) != 0) {
                FindClose(hFind);
                return -1;
            }
        } else {
            if (copy_single_file(next_src, next_dst) != 0) {
                FindClose(hFind);
                return -1;
            }
        }
    } while (FindNextFileA(hFind, &ffd) != 0);

    FindClose(hFind);
    return 0;
#else
    DIR *d = opendir(src_dir);
    struct dirent *ent;

    if (d == NULL) {
        fprintf(stderr, "error: failed to open template dir %s\n", src_dir);
        return -1;
    }

    while ((ent = readdir(d)) != NULL) {
        char next_src[MK_MAX_PATH];
        char next_dst[MK_MAX_PATH];
        struct stat st;

        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
            continue;
        }
        snprintf(next_src, sizeof(next_src), "%s/%s", src_dir, ent->d_name);
        snprintf(next_dst, sizeof(next_dst), "%s/%s", dst_dir, ent->d_name);

        if (stat(next_src, &st) != 0) {
            closedir(d);
            return -1;
        }

        if (S_ISDIR(st.st_mode)) {
            if (copy_dir_recursive(next_src, next_dst) != 0) {
                closedir(d);
                return -1;
            }
        } else {
            if (copy_single_file(next_src, next_dst) != 0) {
                closedir(d);
                return -1;
            }
        }
    }

    closedir(d);
    return 0;
#endif
}

static int write_mit_license(const char *dst_dir, const char *author) {
    char lic_path[MK_MAX_PATH];
    FILE *fp;

    snprintf(lic_path, sizeof(lic_path), "%s%cLICENSE", dst_dir, MK_SEP);
    fp = fopen(lic_path, "wb");
    if (fp == NULL) {
        perror(lic_path);
        return -1;
    }

    fprintf(fp,
        "MIT License\n"
        "\n"
        "Copyright (c) 2026 %s\n"
        "\n"
        "Permission is hereby granted, free of charge, to any person obtaining a copy\n"
        "of this software and associated documentation files (the \"Software\"), to deal\n"
        "in the Software without restriction, including without limitation the rights\n"
        "to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
        "copies of the Software, and to permit persons to whom the Software is\n"
        "furnished to do so, subject to the following conditions:\n"
        "\n"
        "The above copyright notice and this permission notice shall be included in all\n"
        "copies or substantial portions of the Software.\n"
        "\n"
        "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
        "IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
        "FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
        "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
        "LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
        "OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
        "SOFTWARE.\n",
        author
    );

    fclose(fp);
    return 0;
}

int create_kit_project(const char *lang_dir, const char *project_name) {
    char exe_dir[MK_MAX_PATH];
    char src_kit_dir[MK_MAX_PATH];
    char lic_check[MK_MAX_PATH];

    if (project_name == NULL || project_name[0] == '\0') {
        fprintf(stderr, "error: project name is required\n");
        return 1;
    }

    if (dir_exists(project_name)) {
        fprintf(stderr, "error: '%s' already exists\n", project_name);
        return 1;
    }

    if (get_exe_dir(exe_dir, sizeof(exe_dir)) != 0) {
        fprintf(stderr, "error: failed to resolve executable directory\n");
        return 1;
    }

    snprintf(src_kit_dir, sizeof(src_kit_dir), "%s%ckit%c%s",
             exe_dir, MK_SEP, MK_SEP, lang_dir);
    if (!dir_exists(src_kit_dir)) {
        fprintf(stderr, "error: template directory not found: %s\n", src_kit_dir);
        return 1;
    }

    if (copy_dir_recursive(src_kit_dir, project_name) != 0) {
        return 1;
    }

    snprintf(lic_check, sizeof(lic_check), "%s%cLICENSE", project_name, MK_SEP);
    if (fopen(lic_check, "rb") == NULL) {
        if (write_mit_license(project_name, resolve_author()) != 0) {
            return 1;
        }
    } else {
        /* すでにコピーされたファイルハンドルを閉じるために再オープン不要だが念のため */
    }

    printf("[mk] created %s project '%s'\n", lang_dir, project_name);
    return 0;
}
