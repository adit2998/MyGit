#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>


void die(const char *msg) {
    fprintf(stderr, "%s\n", msg);
    exit(1);
}

void create_dir(const char *dir) {
  if (mkdir(dir, 0755) == -1) {
    if (errno != EEXIST) {
        die(strerror(errno));        
    }
  }
}

void write_head() {
  // Create file inside directory
  FILE *f = fopen("sandbox/.git/HEAD", "w");  

  if (!f) { 
      perror("fopen");
      exit(1);
  }

  fprintf(f, "ref: refs/heads/master");  
  fclose(f);
}

void initialize_git() {
  create_dir("sandbox");
  create_dir("sandbox/.git");
  create_dir("sandbox/.git/objects");
  create_dir("sandbox/.git/refs");
  create_dir("sandbox/.git/refs/heads");
  write_head();
}

int main(int argc, char *argv[]) {
  
  if (argc<2) {
    die("Invalid arguments");
  }

  if (strcmp(argv[1], "init") == 0) {
    initialize_git();
  }

  return 0;    
}