#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

#define MAX 2048
#define GLOBAL_BIN_DIR "/home/%s/.local/bin"
#define ALIAS_FILE "/home/%s/.link_aliases"

int is_c_file(const char *filename) {
    const char *ext = strrchr(filename, '.');
    return ext && strcmp(ext, ".c") == 0;
}

void mkdir_if_needed(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        if (mkdir(path, 0755) != 0) {
            perror("mkdir");
            exit(1);
        }
    }
}

void save_alias_history(const char *alias, const char *target, const char *user_home) {
    char file_path[MAX];
    snprintf(file_path, MAX, ALIAS_FILE, user_home);
    FILE *f = fopen(file_path, "a");
    if (!f) { perror("fopen"); exit(1); }
    fprintf(f, "%s = %s\n", alias, target);
    fclose(f);
}

void create_symlink_global(const char *alias, const char *target, const char *user_home) {
    char bin_path[MAX];
    snprintf(bin_path, MAX, GLOBAL_BIN_DIR, user_home);
    mkdir_if_needed(bin_path);

    char alias_path[MAX];
    snprintf(alias_path, MAX, "%s/%s", bin_path, alias);

    unlink(alias_path);
    if (symlink(target, alias_path) != 0) {
        perror("symlink");
        exit(1);
    }

    printf("Created global symlink: %s -> %s\n", alias_path, target);
}

void create_command_wrapper_global(const char *alias, const char *cmd, const char *user_home) {
    char bin_path[MAX];
    snprintf(bin_path, MAX, GLOBAL_BIN_DIR, user_home);
    mkdir_if_needed(bin_path);

    char alias_path[MAX];
    snprintf(alias_path, MAX, "%s/%s", bin_path, alias);

    FILE *f = fopen(alias_path, "w");
    if (!f) { perror("fopen"); exit(1); }
    fprintf(f, "#!/bin/bash\nexec %s \"$@\"\n", cmd);
    fclose(f);
    chmod(alias_path, 0755);

    printf("Created global command alias: %s -> '%s'\n", alias_path, cmd);
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage:\n  %s <alias> = <target_or_command> [--global]\n", argv[0]);
        return 1;
    }

    char *alias = argv[1];
    int global = 0;
    if (argc > 4 && strcmp(argv[argc - 1], "--global") == 0) {
        global = 1;
        argc--;
    }

    if (strcmp(argv[2], "=") != 0) {
        fprintf(stderr, "Error: expected '=' operator\n");
        return 1;
    }

    char target[MAX] = {0};
    for (int i = 3; i < argc; i++) {
        strcat(target, argv[i]);
        if (i != argc - 1) strcat(target, " ");
    }

    // отримуємо домашню директорію користувача
    const char *user_home = getenv("HOME");
    if (!user_home) {
        fprintf(stderr, "Cannot determine HOME directory\n");
        return 1;
    }

    struct stat st;
    if (stat(target, &st) == 0 && !S_ISDIR(st.st_mode)) {
        if (is_c_file(target)) {
            char cmd[MAX];
            snprintf(cmd, MAX, "gcc %s -o %s.out && ./%s.out \"$@\"", target, target, target);

            if (global)
                create_command_wrapper_global(alias, cmd, user_home);
            else {
                FILE *f = fopen(alias, "w");
                if (!f) { perror("fopen"); exit(1); }
                fprintf(f, "#!/bin/bash\n%s\n", cmd);
                fclose(f);
                chmod(alias, 0755);
                printf("Created C file alias: %s -> %s\n", alias, target);
            }
        } else {
            if (global)
                create_symlink_global(alias, target, user_home);
            else {
                unlink(alias);
                if (symlink(target, alias) != 0) { perror("symlink"); exit(1); }
                printf("Created symlink: %s -> %s\n", alias, target);
            }
        }
    } else {
        if (global)
            create_command_wrapper_global(alias, target, user_home);
        else
            create_command_wrapper(alias, target);
    }

    save_alias_history(alias, target, user_home);

    return 0;
}