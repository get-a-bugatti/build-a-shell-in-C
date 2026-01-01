#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

# define BUFFER_MAX_SIZE 128
# define ARGS_MAX 32

typedef struct {
  char* buffer;
  size_t buffer_length;
  ssize_t input_length;
} InputBuffer;

typedef enum {
  INPUT_SUCCESS,
  INPUT_CAPTURE_ERROR,
  INPUT_NO_COMMAND
} InputResult;

InputBuffer* newInputBuffer() {
  InputBuffer* input_buffer = (InputBuffer*)malloc(sizeof(InputBuffer));
  input_buffer->buffer_length = BUFFER_MAX_SIZE;
  input_buffer->buffer = malloc(input_buffer->buffer_length);
  input_buffer->input_length = 0;

  return input_buffer;
}

InputResult capture_input(InputBuffer* input_buffer) {
    if (fgets(input_buffer->buffer, input_buffer->buffer_length, stdin) == NULL) {
     return INPUT_CAPTURE_ERROR;
    }

    input_buffer->buffer[strlen(input_buffer->buffer) - 1] = '\0';

    char* command = strtok(input_buffer->buffer, " ");

    if (command == NULL) {
      return INPUT_NO_COMMAND;
    }

    if (strcmp(command, "echo") == 0) {
      printf("%s\n", input_buffer->buffer + strlen(command) + 1);
    } else if (strcmp(command, "exit") == 0)  {
      exit(EXIT_SUCCESS);
    } else if (strcmp(command, "type") == 0) {
      char* arg;

      while ((arg = strtok(NULL, " ")) != NULL) {
        if (strcmp(arg, "echo") == 0 || strcmp(arg, "exit") == 0 || strcmp(arg, "type") == 0) {
          printf("%s is a shell built in\n", arg);
        } else {
          printf("%s: not found\n", arg);
        }
      }      
    } else {
      printf("%s: command not found\n", input_buffer->buffer);
    }

    return INPUT_SUCCESS;
}


int main(int argc, char *argv[]) {
  // Flush after every printf
  setbuf(stdout, NULL);

  InputBuffer* input_buffer = newInputBuffer();

  while (true) {
    printf("$ ");

    switch(capture_input(input_buffer)) {
      case INPUT_SUCCESS:
        continue;
      case INPUT_CAPTURE_ERROR:
        printf("Error reading input from stdin.\n");
        break;
      case INPUT_NO_COMMAND:
        printf("Please enter a command.\n");
        break;
    }
  
  }
  free(input_buffer->buffer);
  free(input_buffer);

  return EXIT_SUCCESS;
}