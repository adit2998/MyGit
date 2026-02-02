#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HASH_SIZE 41
#define COMMIT_TMP "sandbox/.git/COMMIT_TMP"
#define HEAD_DIR "sandbox/.git/HEAD"

/* From previous phase */
#define HASH_OBJECT_CMD "./hash_object"

void run_hash_object(const char *type, const char *path, char *hash_out) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "%s %s \"%s\"", HASH_OBJECT_CMD, type, path);

    FILE *fp = popen(cmd, "r");
    if (!fp) {
        perror("popen");
        exit(1);
    }

    if (fgets(hash_out, HASH_SIZE, fp) == NULL) {
        fprintf(stderr, "Failed to get hash from %s\n", cmd);
        pclose(fp);
        exit(1);
    }

    size_t len = strlen(hash_out);
    if (len > 0 && hash_out[len - 1] == '\n')
        hash_out[len - 1] = '\0';

    pclose(fp);
}

/* Read parent commit from HEAD if present */
int read_parent_commit(char *parent_hash) {
    FILE *f = fopen(HEAD_DIR, "r");
    if (!f)
        return 0;

    if (!fgets(parent_hash, HASH_SIZE, f)) {
        fclose(f);
        return 0;
    }

    fclose(f);

    size_t len = strlen(parent_hash);
    if (len > 0 && parent_hash[len - 1] == '\n')
        parent_hash[len - 1] = '\0';

    return 1;
}

int main(int argc, char **argv) {
    if (argc < 4 || strcmp(argv[2], "-m") != 0) {
        fprintf(stderr, "Usage: %s <tree-hash> -m \"message\"\n", argv[0]);
        return 1;
    }

    const char *tree_hash = argv[1];
    const char *message = argv[3];

    char parent_hash[HASH_SIZE] = {0};
    int has_parent = read_parent_commit(parent_hash);

    /* Build commit contents */
    FILE *f = fopen(COMMIT_TMP, "w");
    if (!f) {
        perror("fopen commit tmp");
        return 1;
    }

    fprintf(f, "tree %s\n", tree_hash);

    if (has_parent) {
        fprintf(f, "parent %s\n", parent_hash);
    }

    time_t now = time(NULL);
    fprintf(f,
        "author Adit <adit@example.com> %ld +0000\n"
        "committer Adit <adit@example.com> %ld +0000\n\n"
        "%s\n",
        now, now, message
    );

    fclose(f);

    /* Hash and store commit */
    char commit_hash[HASH_SIZE];
    run_hash_object("hash-object", COMMIT_TMP, commit_hash);

    /* Clean up temp file */
    remove(COMMIT_TMP);

    /* Phase 4 output: just print the commit hash */
    printf("%s\n", commit_hash);

    return 0;
}