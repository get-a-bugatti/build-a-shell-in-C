#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *fgets(int size;char s[restrict size], int size, FILE *restrict stream);

int main(int argc, char *argv[]) {
  // Flush after every printf
  setbuf(stdout, NULL);

  // TODO: Uncomment the code below to pass the first stage
  while (true) {
    printf("$ ");

    char command[100];
    fgets(command, sizeof(command), stdin);
    command[strlen(command) - 1] = '\0';

    if (strcmp(command, "exit") == 0) {
      break;
    }

    printf("%s: command not found\n", command);
  }
  

  return 0;
}
