#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>

#define HASH_SIZE 41
#define COMMIT_TMP "sandbox/.git/COMMIT_TMP"
#define HEAD_PATH "sandbox/.git/HEAD"
#define GIT_DIR "sandbox/.git/"

#define HASH_OBJECT_CMD "./hash_object"

/* -------------------------------------------------- */
/* Utilities                                          */
/* -------------------------------------------------- */

void die(const char *msg) {
    perror(msg);
    exit(1);
}

void mkdir_if_missing(const char *path) {
    if (mkdir(path, 0755) == -1 && errno != EEXIST)
        die("mkdir");
}

void ensure_ref_dirs(const char *ref_path) {
    char tmp[256];
    strcpy(tmp, ref_path);

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir_if_missing(tmp);
            *p = '/';
        }
    }
}

void resolve_ref_path(const char *ref, char *out) {
    snprintf(out, 256, "%s%s", GIT_DIR, ref);
}

void run_hash_object(const char *type, const char *path, char *hash_out) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "%s %s \"%s\"", HASH_OBJECT_CMD, type, path);

    FILE *fp = popen(cmd, "r");
    if (!fp)
        die("popen");

    if (!fgets(hash_out, HASH_SIZE, fp))
        die("hash_object");

    hash_out[strcspn(hash_out, "\n")] = '\0';
    pclose(fp);
}

/* -------------------------------------------------- */
/* HEAD + refs                                        */
/* -------------------------------------------------- */

int read_head(char *out) {
    FILE *f = fopen(HEAD_PATH, "r");
    if (!f)
        return 0;

    fgets(out, 256, f);
    fclose(f);

    out[strcspn(out, "\n")] = '\0';

    if (strncmp(out, "ref: ", 5) == 0) {
        memmove(out, out + 5, strlen(out + 5) + 1);
        return 1;
    }
    return 0;
}

int read_ref(const char *path, char *hash_out) {
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;

    fgets(hash_out, HASH_SIZE, f);
    fclose(f);

    hash_out[strcspn(hash_out, "\n")] = '\0';
    return 1;
}

void write_ref(const char *path, const char *hash) {
    ensure_ref_dirs(path);

    FILE *f = fopen(path, "w");
    if (!f)
        die("write_ref");

    fprintf(f, "%s\n", hash);
    fclose(f);
}

/* -------------------------------------------------- */
/* MAIN                                               */
/* -------------------------------------------------- */

int main(int argc, char **argv) {
    if (argc < 4 || strcmp(argv[2], "-m") != 0) {
        fprintf(stderr, "Usage: %s <tree-hash> -m \"message\"\n", argv[0]);
        return 1;
    }

    const char *tree_hash = argv[1];
    const char *message = argv[3];

    char head_target[256] = {0};
    char parent_hash[HASH_SIZE] = {0};
    char ref_path[256] = {0};

    int head_is_ref = read_head(head_target);
    int has_parent = 0;

    if (head_is_ref) {
        resolve_ref_path(head_target, ref_path);
        has_parent = read_ref(ref_path, parent_hash);
    }

    /* Build commit */
    FILE *f = fopen(COMMIT_TMP, "w");
    if (!f)
        die("commit tmp");

    fprintf(f, "tree %s\n", tree_hash);
    if (has_parent)
        fprintf(f, "parent %s\n", parent_hash);

    time_t now = time(NULL);
    fprintf(f,
        "author Adit <adit@example.com> %ld +0000\n"
        "committer Adit <adit@example.com> %ld +0000\n\n"
        "%s\n",
        now, now, message
    );

    fclose(f);

    char commit_hash[HASH_SIZE];
    run_hash_object("hash-object", COMMIT_TMP, commit_hash);
    remove(COMMIT_TMP);

    /* Advance branch */
    if (head_is_ref) {
        write_ref(ref_path, commit_hash);
    }

    printf("%s\n", commit_hash);
    return 0;
}