#include "makekit.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 前後の空白・改行を削る */
static char *trim_ws(char *s) {
    char *end;
    while (*s && isspace((unsigned char)*s)) {
        s++;
    }
    if (*s == '\0') {
        return s;
    }
    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
    return s;
}

/* 行頭または空白直後のコメント（# または //）を落とす */
static void strip_comment(char *s) {
    size_t i = 0;
    int in_single = 0;
    int in_double = 0;

    while (s[i] != '\0') {
        if (s[i] == '\'' && !in_double) {
            in_single = !in_single;
        } else if (s[i] == '"' && !in_single) {
            in_double = !in_double;
        } else if (!in_single && !in_double) {
            if (s[i] == '#') {
                s[i] = '\0';
                break;
            }
            if (s[i] == '/' && s[i + 1] == '/') {
                if (i == 0 || isspace((unsigned char)s[i - 1])) {
                    s[i] = '\0';
                    break;
                }
            }
        }
        i++;
    }
}

/* "Clean: a, b, c" のカンマ区切りを keep 配列へ追加 */
static void parse_clean_list(const char *val, MkFile *out) {
    char buf[MK_MAX_CMD];
    char *tok;
    char *item;

    snprintf(buf, sizeof(buf), "%s", val);
    tok = strtok(buf, ",");
    while (tok != NULL && out->keep_count < MK_MAX_KEEP) {
        item = trim_ws(tok);
        if (*item != '\0') {
            snprintf(out->keep[out->keep_count], MK_MAX_PATH, "%s", item);
            out->keep_count++;
        }
        tok = strtok(NULL, ",");
    }
}

/* コマンドを cmds 配列へ追加 */
static void add_cmd(MkFile *out, MkCmdKind kind, const char *val) {
    const char *p = val;
    while (*p && isspace((unsigned char)*p)) {
        p++;
    }
    if (*p == '\0') {
        return;
    }
    if (out->cmd_count >= MK_MAX_CMDS) {
        fprintf(stderr, "warning: too many commands (max %d)\n", MK_MAX_CMDS);
        return;
    }
    out->cmds[out->cmd_count].kind = kind;
    snprintf(out->cmds[out->cmd_count].text, MK_MAX_CMD, "%s", p);
    out->cmd_count++;
}

int parse_mkfile(const char *path, MkFile *out) {
    FILE *fp;
    char line[MK_MAX_LINE];
    char *p;
    int in_build = 0;

    memset(out, 0, sizeof(*out));

    fp = fopen(path, "rb");
    if (fp == NULL) {
        perror(path);
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        strip_comment(line);
        p = trim_ws(line);
        if (*p == '\0') {
            continue;
        }

        if (!in_build) {
            if (strncmp(p, "Build()", 7) == 0) {
                in_build = 1;
                if (strchr(p, '{') != NULL) {
                    continue;
                }
            } else if (strcmp(p, "{") == 0) {
                in_build = 1;
            }
            continue;
        }

        if (strcmp(p, "}") == 0) {
            in_build = 0;
            break;
        }

        if (strncmp(p, "Clean:", 6) == 0) {
            parse_clean_list(p + 6, out);
        } else if (strncmp(p, "pws:", 4) == 0) {
            add_cmd(out, CMD_PWS, p + 4);
        } else if (strncmp(p, "bash:", 5) == 0) {
            add_cmd(out, CMD_BASH, p + 5);
        } else if (strncmp(p, "all:", 4) == 0) {
            add_cmd(out, CMD_ALL, p + 4);
        } else {
            fprintf(stderr, "warning: unknown directive in Build(): %s\n", p);
        }
    }

    fclose(fp);
    return 0;
}
