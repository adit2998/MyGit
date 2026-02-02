# MyGit
Basic project to build a clone of git to understand inner workings.

**To initialize repo**

./mygit init

**To generate and store blob object**

Compile with: clang hash_object.c -o hash_git \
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


**To generate and store trees**
Compile with: clang tree.c -o tree

<!-- This will create the tree object and return a hash of the tree -->
./tree write-tree <folder-name>

<!-- This will display the folder structure in readable format -->
./tree ls-tree <hash_id>
<!-- Eg. Folder structure is test
                                - abc
                                    - xyz
                                        - h4.txt
                                    - h2.txt
                                    - h3.txt
                                - def
                                - h1.txt
 -->

<!-- It will return something like this: 
    040000 tree 8efef893392c3e7f4331a94a6a4d6fce4ffb4a5c    abc
    040000 tree e69de29bb2d1d6434b8b29ae775ad8c2e48c5391    def
    100644 blob b17fd66e9727833a9bd4da8e678803e581a2f676    h1.txt
-->

<!--  
    040000 - represents directory
    100644 - represents file
-->

<!-- 
    Running ./tree ls-tree 8efef893392c3e7f4331a94a6a4d6fce4ffb4a5c will give the tree for abc along with its sub directories and files.
 -->


**To generate and store commits**
Compile with: clang commit.c -o commit

<!-- Phase 4 -->
<!-- This will create a commit file (with references to a tree and parent commit), hash it, store it in .git/objects -->
./commit <tree_hash> -m "Initial commit"

<!-- The object can be read as usual with this command -->
./hash_object read-object <commit_id>

<!-- Phase 5 -->
<!-- This will create an entry in the .git/refs/heads/master (the branch name can be anything) --> 
Compile with: clang commit_p5.c -o commit_p5
./commit_p5 8efef893392c3e7f4331a94a6a4d6fce4ffb4a5c -m "First commit" 
<!-- This will return a commit id -->
<!-- This commit id will be stored in the .git/refs/heads/master file. Can verify the contents of the file -->