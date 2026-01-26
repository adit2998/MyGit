#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#define SHA1_BYTES 20
#define SHA1_HEX 41
#define OBJECTS_DIR "sandbox/.git/objects"

// --------------------
// Helpers
// --------------------
void hex_to_raw(const char *hex, unsigned char *out) {
    for (int i = 0; i < 20; i++) {
        sscanf(hex + 2*i, "%2hhx", &out[i]);
    }
}

void raw_to_hex(const unsigned char *raw, char *hex) {
    for (int i = 0; i < SHA1_BYTES; i++)
        sprintf(hex + i*2, "%02x", raw[i]);
    hex[40] = '\0';
}

// --------------------
// Call existing hash_object
// --------------------
void hash_file(const char *path, unsigned char *out_hash) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "./hash_object \"%s\"", path);

    FILE *fp = popen(cmd, "r");
    if (!fp) { perror("popen"); exit(1); }

    char hex[SHA1_HEX];
    if (!fgets(hex, sizeof(hex), fp)) {
        fprintf(stderr, "Failed to read hash for %s\n", path);
        exit(1);
    }

    pclose(fp);
    hex[40] = '\0';
    hex_to_raw(hex, out_hash);
}

// --------------------
// Tree structs
// --------------------
typedef struct {
    char mode[7];
    char name[256];
    unsigned char sha1[SHA1_BYTES];
} tree_entry;

int should_ignore(const char *name) {
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strcmp(name, ".git") == 0;
}

int tree_entry_cmp(const void *a, const void *b) {
    return strcmp(((tree_entry*)a)->name, ((tree_entry*)b)->name);
}

// --------------------
// Forward declarations
// --------------------
void write_tree_recursive(const char *dir_path, unsigned char out_sha1[SHA1_BYTES]);
void write_tree_object(tree_entry *entries, size_t entry_count, unsigned char out_sha1[SHA1_BYTES]);

// --------------------
// Recursive tree creation
// --------------------
void write_tree_recursive(const char *dir_path, unsigned char out_sha1[SHA1_BYTES]) {
    DIR *dir = opendir(dir_path);
    if (!dir) { perror("opendir"); exit(1); }

    tree_entry *entries = NULL;
    size_t entry_count = 0;
    struct dirent *ent;

    while ((ent = readdir(dir)) != NULL) {
        if (should_ignore(ent->d_name)) continue;

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, ent->d_name);

        struct stat st;
        if (lstat(full_path, &st) < 0) { perror("lstat"); exit(1); }

        entries = realloc(entries, sizeof(tree_entry)*(entry_count+1));
        tree_entry *e = &entries[entry_count++];
        memset(e, 0, sizeof(tree_entry));
        strcpy(e->name, ent->d_name);

        if (S_ISDIR(st.st_mode)) {
            strcpy(e->mode, "040000");
            write_tree_recursive(full_path, e->sha1);
        } else if (S_ISREG(st.st_mode)) {
            strcpy(e->mode, (st.st_mode & S_IXUSR) ? "100755" : "100644");
            hash_file(full_path, e->sha1);
        } else {
            entry_count--;
        }
    }
    closedir(dir);

    write_tree_object(entries, entry_count, out_sha1);
    free(entries);
}

// --------------------
// Write tree object using temporary file & hash_object
// --------------------
void write_tree_object(tree_entry *entries, size_t entry_count, unsigned char out_sha1[SHA1_BYTES]) {
    qsort(entries, entry_count, sizeof(tree_entry), tree_entry_cmp);

    // build content
    size_t content_size = 0;
    for (size_t i = 0; i < entry_count; i++)
        content_size += strlen(entries[i].mode)+1 + strlen(entries[i].name)+1 + SHA1_BYTES;

    unsigned char *content = malloc(content_size);
    unsigned char *p = content;
    for (size_t i = 0; i < entry_count; i++) {
        int n = sprintf((char*)p, "%s %s", entries[i].mode, entries[i].name);
        p += n + 1;
        memcpy(p, entries[i].sha1, SHA1_BYTES);
        p += SHA1_BYTES;
    }

    char tmpfile[] = "/tmp/mygit_tree_XXXXXX";
    int fd = mkstemp(tmpfile);
    FILE *f = fdopen(fd, "wb");
    fwrite(content, 1, content_size, f);
    fclose(f);

    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "./hash_object \"%s\"", tmpfile);

    FILE *fp = popen(cmd, "r");
    if (!fp) { perror("popen"); exit(1); }

    char hex[SHA1_HEX];
    if (!fgets(hex, sizeof(hex), fp)) { fprintf(stderr, "Failed to hash tree\n"); exit(1); }
    pclose(fp);
    remove(tmpfile);

    hex[40] = '\0';
    hex_to_raw(hex, out_sha1);
    free(content);
}

// --------------------
// LS-TREE: fully functional
// --------------------
void ls_tree(const unsigned char sha1[SHA1_BYTES]) {
    char hex[SHA1_HEX];
    raw_to_hex(sha1, hex);

    // build object path
    char path[128];
    snprintf(path, sizeof(path), "%s/%.2s/%s", OBJECTS_DIR, hex, hex+2);

    FILE *f = fopen(path, "rb");
    if (!f) { perror("fopen"); return; }

    // read compressed
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);

    unsigned char *compressed = malloc(sz);
    fread(compressed, 1, sz, f);
    fclose(f);

    // decompress
    unsigned char buf[1024*1024]; // 1MB max
    uLongf buflen = sizeof(buf);
    uncompress(buf, &buflen, compressed, sz);
    free(compressed);

    // skip header "tree <size>\0"
    unsigned char *p = buf;
    while (*p != 0) p++;
    p++;

    // parse entries
    unsigned char *end = buf + buflen;
    while (p < end) {
        char mode[8], name[256];
        int i = 0;
        while (*p != ' ') mode[i++] = *p++;
        mode[i] = '\0';
        p++;

        i = 0;
        while (*p != 0) name[i++] = *p++;
        name[i] = '\0';
        p++;

        unsigned char sha[SHA1_BYTES];
        memcpy(sha, p, SHA1_BYTES);
        p += SHA1_BYTES;

        char shahex[SHA1_HEX];
        raw_to_hex(sha, shahex);

        const char *type = strcmp(mode, "040000")==0 ? "tree" : "blob";
        printf("%s %s %s\t%s\n", mode, type, shahex, name);
    }
}

// --------------------
// Commands
// --------------------
void cmd_write_tree() {
    unsigned char sha1[SHA1_BYTES];
    write_tree_recursive(".", sha1);

    char hex[SHA1_HEX];
    raw_to_hex(sha1, hex);
    printf("Root tree hash: %s\n", hex);
}

void cmd_ls_tree(const char *hex_hash) {
    unsigned char sha1[SHA1_BYTES];
    hex_to_raw(hex_hash, sha1);
    ls_tree(sha1);
}

// --------------------
// main
// --------------------
int main(int argc, char *argv[]) {
    if (argc < 2) { fprintf(stderr, "usage: mygit <command> [args]\n"); return 1; }

    if (strcmp(argv[1], "write-tree") == 0) { cmd_write_tree(); return 0; }
    if (strcmp(argv[1], "ls-tree") == 0) {
        if (argc != 3) { fprintf(stderr, "usage: mygit ls-tree <tree-hash>\n"); return 1; }
        cmd_ls_tree(argv[2]);
        return 0;
    }

    fprintf(stderr, "unknown command: %s\n", argv[1]);
    return 1;
}