#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

#define BUFFER_MAX_SIZE 128
#define ARGS_MAX 32
#define MAX_ARG_LEN 128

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

bool executeInPath(char** args, int argc) {
  char* pathfile = traversePathForFile(args[0]);
  if (!pathfile) return false;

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

  return true;
}

typedef int (*builtin_func)(char **args, int argc);

typedef struct {
  const char* name;
  builtin_func func;
} BuiltInCommand;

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

int builtin_echo(char **args, int argc);
int builtin_exit(char **args, int argc);
int builtin_type(char **args, int argc);
int builtin_pwd(char **args, int argc);
int builtin_cd(char **args, int argc);

BuiltInCommand builtins[] = {
    {"echo", builtin_echo},
    {"exit", builtin_exit},
    {"type", builtin_type},
    {"pwd", builtin_pwd},
    {"cd", builtin_cd}
};

int len_builtins = sizeof(builtins) / sizeof(builtins[0]);

int builtin_echo(char **args, int argc) {
  for(int i = 1; i < argc; i++) {
    printf("%s ", args[i]);
  }
  printf("\n");
  return 0;
}

int builtin_exit(char **args, int argc) {
  exit(EXIT_SUCCESS);
  return 1;
}

int builtin_type(char **args, int argc) {

  for (int i = 1; i < argc; i++) {
    bool isBuiltIn = false;
    for (int j = 0; j < len_builtins; j++) {
      if (strcmp(args[i], builtins[j].name) == 0) {
        printf("%s is a shell builtin\n", args[i]);
        isBuiltIn = true;
      }   
    }

    if (isBuiltIn) {
      continue;
    }

    char* pathfile = traversePathForFile(args[i]); // or, somewhere in PATH, user-made , so, check for file = argname in PATH.
    
    if (pathfile) {
      printf("%s is %s\n", args[i], pathfile);
    }
    else {
      printf("%s: not found\n", args[i]);
    }
  }
}

int builtin_pwd(char **args, int argc) {
  char* cwd = getcwd(NULL, 0);

  if (cwd == NULL) {
    perror("getcwd");
  } else {
    printf("%s\n", cwd);
  }

  return 0;
}

int builtin_cd(char **args, int argc) {
  if (argc > 2) {
    printf("cd: too many arguments\n");
    return 1;
  }

  char* home = getenv("HOME");
  char* path = args[1];
  
  if (strcmp(path, "~") == 0) {
    path = home;
  }

  if (!path) {
    printf("cd: HOME not set\n");
    return 1;
  }

  if (chdir(path) == -1) {
    printf("cd: %s: No such file or directory\n", args[1]);
  }
  
  return 0;
}

int parse_input(char* input, char** args) {
  int arg_index = 0;
  int char_index = 0;

  char current[MAX_ARG_LEN];
  int current_len = 0;

  enum {NORMAL, SINGLE, DOUBLE, SLASH, SLASH_IN_DOUBLE} state = NORMAL;

  for(int i = 0; input[i] != '\0'; i++) {
    char c = input[i];

    if (state == NORMAL) { // not inside Quotes
      if (c == ' ') {
        if (current_len > 0) {
          current[current_len] = '\0';

          if (arg_index > ARGS_MAX) {
            return -1;
          }

          args[arg_index++] = strdup(current);
          current_len = 0;
        }
      }
      else if (c == '\'') {
        state = SINGLE;
      }
      else if (c == '"') {
        state = DOUBLE;
      }
      else if (c == '\\') {
        state = SLASH;
      }
      else {
        current[current_len++] = c;
      }
    }

    else if (state == SINGLE) {
      if (c == '\'') {
        state = NORMAL;
      }
      else {
        current[current_len++] = c;
      }
    }

    else if (state == DOUBLE) {
      if (c == '"') {
        state = NORMAL;
      }
      else if (c == '\\') {
        state = SLASH_IN_DOUBLE;
      }
      else {
        current[current_len++] = c;
      }
    }

    else if (state == SLASH) {
      state = NORMAL;
      current[current_len++] = c;
    }

    else if (state == SLASH_IN_DOUBLE) {
      state = DOUBLE;

      if (c == '"' || c == '\\') {
        current[current_len++] = c;
      } else {
        current[current_len++] = '\\';
        current[current_len++] = c;
      }
    }
  }

    // push last argument 
    if (current_len > 0) {
      current[current_len] = '\0';
      args[arg_index++] = strdup(current);
    }

    args[arg_index] = NULL;
    return arg_index;

}

InputResult capture_input(InputBuffer *input_buffer) {
  if (fgets(input_buffer->buffer, input_buffer->buffer_length, stdin) == NULL) {
    return INPUT_CAPTURE_ERROR;
  }
  input_buffer->buffer[strlen(input_buffer->buffer) - 1] = '\0';
  
  char* args[ARGS_MAX];

  int argc = parse_input(input_buffer->buffer, args);
  if (argc == -1) {
    printf("Can't have more than MAX arguments (32).");
    return INPUT_NO_COMMAND;
  }

  for(int i = 0; i < len_builtins; i++) {
    if (strcmp(builtins[i].name, args[0]) == 0) {
      builtins[i].func(args, argc);
      return INPUT_SUCCESS;
    }
  }

  if (executeInPath(args, argc)) {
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