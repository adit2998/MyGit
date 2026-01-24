# MyGit
Basic project to build a clone of git to understand inner workings

**To initialize repo**

./mygit init

**To generate and store blob object**

Run: clang hash_object.c -o hash_object \
  -I/opt/homebrew/opt/openssl/include \
  -L/opt/homebrew/opt/openssl/lib \
  -lssl -lcrypto -lz

./hash_object hello.txt

**To create trees**
