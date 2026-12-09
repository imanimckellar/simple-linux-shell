#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/wait.h>

#include "utils.h"

#define PROMPT "malachi@debian $ "
#define HISTORY_FILE ".421history"
#define MAX_HISTORY 10

static char *g_history[MAX_HISTORY];
static int g_history_count = 0;

static int tokenize_raw(const char *raw_line, char ***tokens_out) {
    int capacity = 8;
    int count = 0;
    char **tokens = malloc(sizeof(char *) * capacity);
    const char *cursor = raw_line;

    if(!tokens)
        return -1;

    while(*cursor) {
        while(*cursor && isspace((unsigned char)*cursor))
            ++cursor;

        if(!*cursor)
            break;

        int rel_pos = first_unquoted_space(cursor);
        size_t tok_len = (rel_pos == -1) ? strlen(cursor) : (size_t)rel_pos;

        char *tok = malloc(tok_len + 1);
        if(!tok) {
            for(int i = 0; i < count; ++i) free(tokens[i]);
            free(tokens);
            return -1;
        }

        memcpy(tok, cursor, tok_len);
        tok[tok_len] = '\0';

        if(count == capacity) {
            capacity *= 2;
            char **grown = realloc(tokens, sizeof(char *) * capacity);
            if(!grown) {
                free(tok);
                for(int i = 0; i < count; ++i) free(tokens[i]);
                free(tokens);
                return -1;
            }
            tokens = grown;
        }

        tokens[count++] = tok;
        cursor += tok_len;
    }

    *tokens_out = tokens;
    return count;
}

static void free_tokens(char **tokens, int count) {
    for(int i = 0; i < count; ++i)
        free(tokens[i]);
    free(tokens);
}

static void history_push(const char *raw_line) {
    if(g_history_count == MAX_HISTORY) {
        free(g_history[0]);
        memmove(&g_history[0], &g_history[1], sizeof(char *) * (MAX_HISTORY - 1));
        g_history_count--;
    }
    g_history[g_history_count++] = strdup(raw_line);
}

static void history_print(void) {
    for(int i = 0; i < g_history_count; ++i)
        printf("%s\n", g_history[i]);
}

static void history_free_all(void) {
    for(int i = 0; i < g_history_count; ++i)
        free(g_history[i]);
}

static void builtin_procread(char **argv, int argc) {
    if(argc < 2) {
        fprintf(stderr, "procread: one argument required\n");
        return;
    }
    if(argc > 2) {
        fprintf(stderr, "procread: only a single argument allowed\n");
        return;
    }
    if(argv[1][0] == '/') {
        fprintf(stderr, "procread: file cannot start with a slash\n");
        return;
    }

    char path[512];
    snprintf(path, sizeof(path), "/proc/%s", argv[1]);

    FILE *fp = fopen(path, "r");
    if(!fp) {
        fprintf(stderr, "ERROR: command failed, does the file exist?\n");
        return;
    }

    int c;
    while((c = fgetc(fp)) != EOF)
        putchar(c);

    fclose(fp);
}

int main(void) {
    char *line = NULL;
    size_t line_cap = 0;
    ssize_t line_len;
    int running = 1;
    FILE *hist_fp;

    hist_fp = fopen(HISTORY_FILE, "w");
    if(hist_fp) fclose(hist_fp);

    while(running) {
        printf(PROMPT);
        fflush(stdout);

        line_len = getline(&line, &line_cap, stdin);
        if(line_len == -1) {
            printf("\n");
            break;
        }

        if(line_len > 0 && line[line_len - 1] == '\n') {
            line[line_len - 1] = '\0';
            line_len--;
        }

        if(line_len == 0)
            continue;

        hist_fp = fopen(HISTORY_FILE, "a");
        if(hist_fp) {
            fprintf(hist_fp, "%s\n", line);
            fclose(hist_fp);
        }
        history_push(line);

        char **raw_tokens;
        int tok_count = tokenize_raw(line, &raw_tokens);

        if(tok_count <= 0) {
            free_tokens(raw_tokens, tok_count);
            continue;
        }

        if(raw_tokens[0][0] == '\'' || raw_tokens[0][0] == '"') {
            fprintf(stderr, "shell: command not found: %s\n", raw_tokens[0]);
            free_tokens(raw_tokens, tok_count);
            continue;
        }

        char **argv_clean = malloc(sizeof(char *) * (tok_count + 1));
        int failed = 0;

        for(int i = 0; i < tok_count; ++i) {
            argv_clean[i] = unescape(raw_tokens[i], stderr);
            if(!argv_clean[i]) {
                failed = 1;
                break;
            }
        }

        if(failed) {
            for(int i = 0; i < tok_count; ++i)
                if(argv_clean[i]) free(argv_clean[i]);
            free(argv_clean);
            free_tokens(raw_tokens, tok_count);
            continue;
        }

        argv_clean[tok_count] = NULL;

        if(strcmp(argv_clean[0], "exit") == 0) {
            if(tok_count > 1)
                fprintf(stderr, "shell: exit takes no arguments\n");
            else
                running = 0;
        }
        else if(strcmp(argv_clean[0], "history") == 0) {
            history_print();
        }
        else if(strcmp(argv_clean[0], "procread") == 0) {
            builtin_procread(argv_clean, tok_count);
        }
        else {
            pid_t pid = fork();

            if(pid < 0) {
                perror("shell: fork failed");
            }
            else if(pid == 0) {
                execvp(argv_clean[0], argv_clean);
                fprintf(stderr, "shell: command not found: %s\n", argv_clean[0]);
                _exit(127);
            }
            else {
                int status;
                waitpid(pid, &status, 0);
            }
        }

        for(int i = 0; i < tok_count; ++i)
            free(argv_clean[i]);
        free(argv_clean);
        free_tokens(raw_tokens, tok_count);
    }

    free(line);
    history_free_all();

    return 0;
}
