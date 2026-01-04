#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#define BUFFER_MAX_SIZE 128
#define ARGS_MAX 32

#ifdef _WIN32
//..
#else
#include <unistd.h>
#define DELIM ":"
#endif

char *path;

char *build_fpath(const char *dir, const char *file) {
  size_t len = strlen(dir) + strlen(file) + 2;
  char *result = malloc(len);

#ifdef _WIN32
//..
#else
  snprintf(result, len, "%s/%s", dir, file);
#endif

  return result;
}

int is_executable(const char *abs_filepath) {

#ifdef _WIN32
 // no need to check.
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

char* traversePathForFile(const char* arg) { // two reasons to traverse path - type and just running execs
  char* path_copy = strdup(path);
  if (!path_copy) return false;

  char* saveptr;
  char *binpath = strtok_r(path_copy, DELIM, &saveptr);

  while (binpath != NULL) {
    char* fullpath = build_fpath(binpath, arg);
    if (is_executable(fullpath) == 0) {
      free(path_copy);
      return fullpath;
    }

    binpath = strtok_r(NULL, DELIM, &saveptr);
  }

  return NULL;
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
    return INPUT_SUCCESS;
  } 
  else if (strcmp(arg, "exit") == 0) { // execute 'exit
    exit(EXIT_SUCCESS);
  } 
  else if (strcmp(arg, "type") == 0) { // execute `type`

    while ((arg = strtok_r(NULL, " ", &saveptr)) != NULL) { // loops thru `args` for `type`.
      if (                                         // either shell built-in
          strcmp(arg, "echo") == 0 ||
          strcmp(arg, "exit") == 0 ||
          strcmp(arg, "type") == 0
        ) {
        printf("%s is a shell builtin\n", arg);
      } 
      else {
        char* pathfile = traversePathForFile(arg); // or, somewhere in PATH, user-made , so, check for file = argname in PATH.
        
        if (pathfile) {
          printf("%s is %s\n", arg, pathfile);
        }
        else {
          printf("%s: not found\n", arg);
        }
      }
    }

    return INPUT_SUCCESS;
  } else {

    // check in PATH if command exists.
    char* pathfile = traversePathForFile(arg);
    if (!pathfile) return INPUT_NO_COMMAND;

    char* args[ARGS_MAX];
    int argc = 0;

    // First arg is fullpath to first-argument.
    args[argc++] = arg;

    char* arg = strtok_r(NULL, " ", &saveptr);
    while (arg != NULL && argc < ARGS_MAX) { // loops thru `args`.
      args[argc++] = arg;
      arg = strtok_r(NULL, " ", &saveptr);
    }

    args[argc] = NULL;

    // Exec filepath to path for arg (pathfile).

    pid_t pid = fork();

    if (pid == 0) {
      execv(pathfile, args);
      perror("execv");
      exit(1);
    } 
    else if (pid > 0) {
      waitpid(pid, NULL, 0);
    } 
    else {
      perror("fork");
    }

    return INPUT_SUCCESS;
  }

  return INPUT_NO_COMMAND;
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
      printf("%s: command not found\n", input_buffer->buffer);
      break;
    }
  }
  free(input_buffer->buffer);
  free(input_buffer);

  return EXIT_SUCCESS;
}