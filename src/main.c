#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUFFER_MAX_SIZE 128
#define ARGS_MAX 32

#ifdef _WIN32
#include <io.h>
#define F_OK 0
#define DELIM ";"
#else
#include <unistd.h>
#define DELIM ":"
#endif

char *path;

char *build_fpath(const char *dir, const char *file) {
  size_t len = strlen(dir) + strlen(file) + 2;
  char *result = malloc(len);

#ifdef _WIN32
  snprintf(result, len, "%s\\%s", dir, file);
#else
  snprintf(result, len, "%s/%s", dir, file);
#endif

  return result;
}

int is_executable(const char *dir, const char *file) {
  const char *abs_filepath = build_fpath(dir, file);

#ifdef _WIN32
  if (_access(abs_filepath, F_OK) != 0) {
    return -1;
  }

  const char *ext = strrchr(abs_filepath, ".");
  if (!ext)
    return -1;

  if (strcmp(ext, ".exe") || strcmp(ext, ".bat") || strcmp(ext, ".com") ||
      strcmp(ext, ".cmd")) {
    return 0;
  } else {
    return -1;
  }

#else
  return access(abs_filepath, X_OK);
#endif
}

typedef struct {
  char *buffer;
  size_t buffer_length;
  ssize_t input_length;
} InputBuffer;

typedef enum {
  INPUT_SUCCESS,
  INPUT_CAPTURE_ERROR,
  INPUT_NO_COMMAND
} InputResult;

InputBuffer *newInputBuffer() {
  InputBuffer *input_buffer = (InputBuffer *)malloc(sizeof(InputBuffer));
  input_buffer->buffer_length = BUFFER_MAX_SIZE;
  input_buffer->buffer = malloc(input_buffer->buffer_length);
  input_buffer->input_length = 0;

  return input_buffer;
}

bool traversePath(const char* arg) {
  char* path_copy = strdup(path);
  if (!path_copy) return false;

  char* saveptr;
  char *binpath = strtok_r(path_copy, DELIM, &saveptr);

  while (binpath != NULL) {
    if (is_executable(binpath, arg) == 0) {
      printf("%s is %s\n", arg, binpath);
      return true;
    }

    binpath = strtok_r(NULL, DELIM, &saveptr);
  }

  return false;
}

InputResult capture_input(InputBuffer *input_buffer) {
  if (fgets(input_buffer->buffer, input_buffer->buffer_length, stdin) == NULL) {
    return INPUT_CAPTURE_ERROR;
  }

  input_buffer->buffer[strlen(input_buffer->buffer) - 1] = '\0';

  char* saveptr;
  char *arg = strtok_r(input_buffer->buffer, " ", &saveptr);

  if (arg == NULL) {
    return INPUT_NO_COMMAND;
  }

  if (strcmp(arg, "echo") == 0) { // execute 'echo'
    printf("%s\n", input_buffer->buffer + strlen(arg) + 1);
  } 
  else if (strcmp(arg, "exit") == 0) { // execute 'exit
    exit(EXIT_SUCCESS);
  } 
  else if (strcmp(arg, "type") == 0) { // execute `type`

    while ((arg = strtok_r(NULL, " ", &saveptr)) != NULL) { // loops thru `args` for `type`.
      if (
          strcmp(arg, "echo") == 0 ||
          strcmp(arg, "exit") == 0 ||
          strcmp(arg, "type") == 0
        ) {
        printf("%s is a shell builtin\n", arg);
      } 
      else {
        // Check in PATH's bin locations.
        if (!(traversePath(arg))) {
          printf("%s: not found\n", arg);
        }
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

  InputBuffer *input_buffer = newInputBuffer();

  while (true) {
    path = getenv("PATH");
    printf("$ ");

    switch (capture_input(input_buffer)) {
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