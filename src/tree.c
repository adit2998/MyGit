#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define HASH_OBJECT_CMD "./hash_object"   // Path to your Phase 2 binary

typedef struct {
    char *name;
    char mode[8];  // 100644 or 040000
    char hash[41]; // SHA1 hex
    int is_dir;
} TreeEntry;

/* -------------------------
   Lexicographic sort
   ------------------------- */
int cmp_entries(const void *a, const void *b) {
    return strcmp(((TreeEntry *)a)->name, ((TreeEntry *)b)->name);
}

/* -------------------------
   Run hash_object command and capture stdout
   ------------------------- */
void run_hash_object(const char *type, const char *path, char *hash_out) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "%s %s \"%s\"", HASH_OBJECT_CMD, type, path);

    FILE *fp = popen(cmd, "r");
    if (!fp) {
        perror("popen");
        exit(1);
    }

    if (fgets(hash_out, 41, fp) == NULL) {
        fprintf(stderr, "Failed to get hash from %s\n", cmd);
        pclose(fp);
        exit(1);
    }

    // Remove trailing newline
    size_t len = strlen(hash_out);
    if (hash_out[len - 1] == '\n') hash_out[len - 1] = '\0';

    pclose(fp);
}

/* -------------------------
   Recursively build tree
   ------------------------- */
char *write_tree(const char *dir_path) {
    DIR *dir = opendir(dir_path);
    if (!dir) {
        perror("opendir");
        exit(1);
    }

    TreeEntry *entries = NULL;
    size_t count = 0;
    struct dirent *entry;

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        if (strcmp(entry->d_name, ".git") == 0) continue;

        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir_path, entry->d_name);

        struct stat st;
        if (stat(path, &st) < 0) continue;

        TreeEntry te;
        te.name = strdup(entry->d_name);

        if (S_ISDIR(st.st_mode)) {
            te.is_dir = 1;
            strcpy(te.mode, "040000");
            char *sub_hash = write_tree(path); // recurse
            strcpy(te.hash, sub_hash);
            free(sub_hash);
        } else if (S_ISREG(st.st_mode)) {
            te.is_dir = 0;
            strcpy(te.mode, "100644");
            run_hash_object("hash-object", path, te.hash);
        } else {
            continue; // skip symlinks or special files
        }

        entries = realloc(entries, sizeof(TreeEntry) * (count + 1));
        entries[count++] = te;
    }
    closedir(dir);

    /* Sort lexicographically */
    qsort(entries, count, sizeof(TreeEntry), cmp_entries);

    /* Create temporary file for tree content */
    char tmp_file[] = "/tmp/treeXXXXXX";
    int fd = mkstemp(tmp_file);
    if (fd < 0) {
        perror("mkstemp");
        exit(1);
    }
    FILE *f = fdopen(fd, "wb");

    for (size_t i = 0; i < count; i++) {
        fprintf(f, "%s %s", entries[i].mode, entries[i].name);
        fputc('\0', f);

        // Convert hex hash to raw bytes
        for (int j = 0; j < 20; j++) {
            unsigned int byte;
            sscanf(entries[i].hash + j * 2, "%2x", &byte);
            fputc(byte, f);
        }
    }
    fclose(f);

    /* Hash the tree using hash_object */
    char tree_hash[41];
    run_hash_object("hash-object", tmp_file, tree_hash);
    unlink(tmp_file); // remove temp file

    for (size_t i = 0; i < count; i++) free(entries[i].name);
    free(entries);

    return strdup(tree_hash);
}

/* -------------------------
   ls-tree using hash_object read-object
   ------------------------- */
void sha1_to_hex_bytes(const unsigned char *hash, char *hex) {
    for (int i = 0; i < 20; i++) {
        sprintf(hex + (i * 2), "%02x", hash[i]);
    }
    hex[40] = '\0';
}

void ls_tree(const char *hash_hex) {
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "%s read-object %s", HASH_OBJECT_CMD, hash_hex);

    FILE *fp = popen(cmd, "r");
    if (!fp) { perror("popen"); return; }

    unsigned char buf[65536];
    size_t n = fread(buf, 1, sizeof(buf), fp);
    pclose(fp);

    // Skip header "tree <size>\0"
    size_t i = 0;
    while (i < n && buf[i] != '\0') i++;
    i++; // move past '\0' to start of entries

    while (i < n) {
        // Read mode
        char mode[8];
        size_t j = 0;
        while (i < n && buf[i] != ' ') mode[j++] = buf[i++];
        mode[j] = '\0';
        i++; // skip space

        // Read name
        char name[256];
        j = 0;
        while (i < n && buf[i] != '\0') name[j++] = buf[i++];
        name[j] = '\0';
        i++; // skip NULL

        // Read 20-byte SHA1
        if (i + 20 > n) break;
        unsigned char sha_bytes[20];
        memcpy(sha_bytes, buf + i, 20);
        i += 20;

        char hash_str[41];
        sha1_to_hex_bytes(sha_bytes, hash_str);

        // Determine type
        const char *type = (strcmp(mode, "040000") == 0) ? "tree" : "blob";

        printf("%s %s %s\t%s\n", mode, type, hash_str, name);
    }
}

/* -------------------------
   Main
   ------------------------- */
int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr,
            "Usage:\n"
            "  %s hash-object <file>\n"
            "  %s read-object <hash>\n"
            "  %s cat-file <hash>\n"
            "  %s write-tree [dir]\n"
            "  %s ls-tree <tree-hash>\n",
            argv[0], argv[0], argv[0], argv[0], argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "write-tree") == 0) {
        const char *dir = argc >= 3 ? argv[2] : ".";
        char *tree_hash = write_tree(dir);
        printf("%s\n", tree_hash);
        free(tree_hash);
        return 0;
    } else if (strcmp(argv[1], "ls-tree") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s ls-tree <tree-hash>\n", argv[0]);
            return 1;
        }
        ls_tree(argv[2]);
        return 0;
    }

    // Pass through to original hash_object commands
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "%s", HASH_OBJECT_CMD);
    for (int i = 1; i < argc; i++) {
        strcat(cmd, " ");
        strcat(cmd, argv[i]);
    }
    system(cmd);
    return 0;
}