#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <openssl/sha.h>
#include <zlib.h>

#define OBJECTS_DIR "sandbox/.git/objects"

/* =========================
   Utility helpers
   ========================= */

unsigned char *read_file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("fopen");
        exit(1);
    }

    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    rewind(f);

    unsigned char *buffer = malloc(*size);
    fread(buffer, 1, *size, f);
    fclose(f);

    return buffer;
}

void sha1_bytes(const unsigned char *data, size_t len, unsigned char *out) {
    SHA1(data, len, out);
}

void sha1_to_hex(const unsigned char *hash, char *hex) {
    for (int i = 0; i < SHA_DIGEST_LENGTH; i++) {
        sprintf(hex + (i * 2), "%02x", hash[i]);
    }
    hex[40] = '\0';
}

/* =========================
   NEW: read_object (plumbing)
   ========================= */

unsigned char *read_object(
    const char *hash_hex,
    char *type_out,
    size_t *size_out,
    size_t *out_len
) {
    char path[256];
    snprintf(path, sizeof(path), "%s/%.2s/%s",
             OBJECTS_DIR, hash_hex, hash_hex + 2);

    FILE *f = fopen(path, "rb");
    if (!f) {
        perror("fopen object");
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long compressed_size = ftell(f);
    rewind(f);

    unsigned char *compressed = malloc(compressed_size);
    fread(compressed, 1, compressed_size, f);
    fclose(f);

    /* Inflate */
    uLongf decompressed_size = compressed_size * 10;
    unsigned char *decompressed = malloc(decompressed_size);

    if (uncompress(decompressed, &decompressed_size,
                   compressed, compressed_size) != Z_OK) {
        fprintf(stderr, "zlib inflate failed\n");
        exit(1);
    }

    free(compressed);

    /* Parse header: "blob <size>\0" */
    char *space = strchr((char *)decompressed, ' ');
    char *null = strchr((char *)decompressed, '\0');

    strncpy(type_out, (char *)decompressed, space - (char *)decompressed);
    type_out[space - (char *)decompressed] = '\0';

    *size_out = strtoul(space + 1, NULL, 10);
    *out_len = decompressed_size;

    return decompressed;
}

/* =========================
   NEW: cmd_cat_file (porcelain)
   ========================= */

void cmd_cat_file(const char *hash_hex) {
    char type[16];
    size_t size;
    size_t len;

    unsigned char *obj = read_object(hash_hex, type, &size, &len);
    if (!obj) return;

    unsigned char *content = obj + strlen(type) + 1 + 
                              snprintf(NULL, 0, "%zu", size) + 1;

    fwrite(content, 1, size, stdout);
    printf("\n");

    free(obj);
}

/* =========================
   Existing main (hash-object)
   ========================= */

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr,
            "Usage:\n"
            "  %s hash-object <file>\n"
            "  %s read-object <hash>\n"
            "  %s cat-file <hash>\n",
            argv[0], argv[0], argv[0]);
        return 1;
    }

    /* -----------------------
       hash-object
       ----------------------- */
    if (strcmp(argv[1], "hash-object") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s hash-object <file>\n", argv[0]);
            return 1;
        }

        size_t file_size;
        unsigned char *content = read_file(argv[2], &file_size);

        char header[64];
        int header_len = snprintf(header, sizeof(header),
                                  "blob %zu", file_size) + 1;

        size_t object_size = header_len + file_size;
        unsigned char *object = malloc(object_size);

        memcpy(object, header, header_len);
        memcpy(object + header_len, content, file_size);

        unsigned char hash[SHA_DIGEST_LENGTH];
        sha1_bytes(object, object_size, hash);

        char hash_hex[41];
        sha1_to_hex(hash, hash_hex);

        char dir[64];
        snprintf(dir, sizeof(dir), "%s/%.2s", OBJECTS_DIR, hash_hex);
        mkdir(dir, 0755);

        char path[128];
        snprintf(path, sizeof(path), "%s/%s", dir, hash_hex + 2);

        uLongf compressed_size = compressBound(object_size);
        unsigned char *compressed = malloc(compressed_size);

        compress(compressed, &compressed_size, object, object_size);

        FILE *out = fopen(path, "wb");
        fwrite(compressed, 1, compressed_size, out);
        fclose(out);

        printf("%s\n", hash_hex);

        free(content);
        free(object);
        free(compressed);
        return 0;
    }

    /* -----------------------
       read-object (plumbing)
       ----------------------- */
    if (strcmp(argv[1], "read-object") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s read-object <hash>\n", argv[0]);
            return 1;
        }

        char type[16];
        size_t size;
        size_t len;

        unsigned char *obj =
            read_object(argv[2], type, &size, &len);

        if (!obj) return 1;

        fwrite(obj, 1, len, stdout);
        printf("\n");

        free(obj);
        return 0;
    }

    /* -----------------------
       cat-file (porcelain)
       ----------------------- */
    if (strcmp(argv[1], "cat-file") == 0) {
        if (argc != 3) {
            fprintf(stderr, "Usage: %s cat-file <hash>\n", argv[0]);
            return 1;
        }

        cmd_cat_file(argv[2]);
        return 0;
    }

    /* -----------------------
       Unknown command
       ----------------------- */
    fprintf(stderr, "Unknown command: %s\n", argv[1]);
    return 1;
}
