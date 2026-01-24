#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <openssl/sha.h>
#include <zlib.h>

#define OBJECTS_DIR "sandbox/.git/objects"

/* Read entire file into memory */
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

/* Compute SHA-1 */
void sha1_bytes(const unsigned char *data, size_t len, unsigned char *out) {
    SHA1(data, len, out);
}

/* Convert SHA-1 bytes to hex string */
void sha1_to_hex(const unsigned char *hash, char *hex) {
    for (int i = 0; i < SHA_DIGEST_LENGTH; i++) {
        sprintf(hex + (i * 2), "%02x", hash[i]);
    }
    hex[40] = '\0';
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <file>\n", argv[0]);
        return 1;
    }

    /* Step 1: Read file */
    size_t file_size;
    unsigned char *content = read_file(argv[1], &file_size);

    /* Step 2: Build header */
    char header[64];
    int header_len = snprintf(header, sizeof(header), "blob %zu", file_size) + 1;

    /* Step 3: Build full object buffer */
    size_t object_size = header_len + file_size;
    unsigned char *object = malloc(object_size);

    memcpy(object, header, header_len);
    memcpy(object + header_len, content, file_size);

    /* Step 4: Hash object */
    unsigned char hash[SHA_DIGEST_LENGTH];
    sha1_bytes(object, object_size, hash);

    char hash_hex[41];
    sha1_to_hex(hash, hash_hex);

    /* Step 5: Create object path */
    char dir[64];
    snprintf(dir, sizeof(dir), "%s/%.2s", OBJECTS_DIR, hash_hex);
    mkdir(dir, 0755);

    char path[128];
    snprintf(path, sizeof(path), "%s/%s", dir, hash_hex + 2);

    /* Step 6: Compress object */
    uLongf compressed_size = compressBound(object_size);
    unsigned char *compressed = malloc(compressed_size);

    compress(compressed, &compressed_size, object, object_size);

    /* Step 7: Write compressed object to disk */
    FILE *out = fopen(path, "wb");
    fwrite(compressed, 1, compressed_size, out);
    fclose(out);

    printf("Stored blob %s\n", hash_hex);

    free(content);
    free(object);
    free(compressed);

    return 0;
}