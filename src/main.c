#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

# define BUFFER_MAX_SIZE 128


typedef struct {
  char* buffer;
  size_t buffer_length;
  ssize_t input_length;
} InputBuffer;

typedef enum {
  INPUT_CAPTURE_ERROR,
  INPUT_SUCCESS
} InputResult;


void exec_echo(char* buffer) {
  printf("%s\n", buffer);
}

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
    return INPUT_SUCCESS;
}


int main(int argc, char *argv[]) {
  // Flush after every printf
  setbuf(stdout, NULL);

  // TODO: Uncomment the code below to pass the first stage
  InputBuffer* input_buffer = newInputBuffer();

  while (true) {
    printf("$ ");

    switch(capture_input(input_buffer)) {
      case INPUT_CAPTURE_ERROR:
        printf("Error reading input from stdin.");
        break;
    }

    // Check "echo".
    char* command = strtok(input_buffer->buffer, " ");

    if (strcmp(command, "echo") == 0) {
      printf("%s\n", input_buffer->buffer + strlen(command) + 1);
    } else if (strcmp(command, "exit") == 0)  {
      break;
    } else {
      printf("%s : command not found\n", input_buffer->buffer);
    }
  }
  
  free(input_buffer->buffer);
  free(input_buffer);

  return EXIT_SUCCESS;
}
