# MyGit
Basic project to build a clone of git to understand inner workings.

**To initialize repo**

./mygit init

**To generate and store blob object**

Run: clang hash_object.c -o hash_git \
  -I/opt/homebrew/opt/openssl/include \
  -L/opt/homebrew/opt/openssl/lib \
  -lssl -lcrypto -lz

<!-- This will create the hash and store the compressed file in the .git/objects location -->
./hash_git hash-object hello.txt

<!-- This will give the blob object. Eg. "blob <size>" + bytes of actual file content -->
<!-- If it is a text file that contains "hello world", it will give "blob <size>\0 hello world" -->
./hash_git read-object <hash_id>

<!-- This will give the actual contents of the file -->
<!-- If it is a text file that contains "hello world", it will give "hello world" -->
<!-- If it is a image/video/any other format, it will spit out binary. But they still the bytes of that file stored in memory -->
./hash_git cat-file <hash_id>
