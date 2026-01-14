#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/wait.h>

#define BUFFER_MAX_SIZE 128
#define MAX_TOKENS 128
#define MAX_ARG_LEN 128
#define MAX_REDIRS 1024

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

bool executeInPath(char** args) {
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

typedef enum {
  PARSER_SUCCESS,
  PARSER_ERR_OPERATOR_NO_OPERAND,
  PARSER_SYNTAX_ERROR_HANDLED
} ParserResult;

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

typedef struct {
  char* filename;
  int fd_to_redirect;
  int flags;
  bool active;
} RedirectionData;

void executer(char** args, int argc) {
  for(int i = 0; i < len_builtins; i++) {
    if (strcmp(builtins[i].name, args[0]) == 0) {
      builtins[i].func(args, argc);
      return;
    }
  }

  if (executeInPath(args)) {
    return;
  }

  fprintf(stderr, "%s: command not found\n", args[0]);
  return;
}

ParserResult parser(char **tokens, int tokenc, char **args, int* argc, RedirectionData redirs[], bool* hasRedirs) {

  memset(redirs, 0, sizeof(RedirectionData) * MAX_REDIRS);

  int arg_index = 0;

  for(int i = 0; i < tokenc; i++) {
    
    char *op_ptr = strchr(tokens[i], '>');

    if (op_ptr != NULL) {
      char* end_ptr;
      long fd_val = strtol(tokens[i], &end_ptr, 10);

      int fd = (op_ptr == tokens[i]) ? 1: fd_val;

      *hasRedirs = true;
      redirs[fd].active = true;
      redirs[fd].fd_to_redirect = fd;

      // --- Check type (> vs >>) ---
      if (*(op_ptr + 1) == '>') {
        redirs[fd].flags = O_WRONLY | O_CREAT | O_APPEND;
        op_ptr++; // Move past second '>'
      } else {
        redirs[fd].flags = O_WRONLY | O_CREAT | O_TRUNC;
      }


      if (*(op_ptr + 1) == '>' || *(op_ptr + 1) == '&' || *(op_ptr + 1) == '|') {
        fprintf(stderr, "shell: syntax error near unexpected token `%c'\n", *(op_ptr + 1));
        return PARSER_SYNTAX_ERROR_HANDLED;
      }
      // --- FIND FILENAME ---
      // Case A : Attached (e.g., "12>file.txt")
      else if (*(op_ptr + 1) != '\0') {
        redirs[fd].filename = op_ptr + 1;
      }
      // Case B : Detached (e.g., "12> file.txt")
      else if (i + 1 < tokenc) {
        redirs[fd].filename = tokens[++i]; // Peek and consume next.
      }
      else {
        return PARSER_ERR_OPERATOR_NO_OPERAND;
      }

      continue;
    }

    // 2. logic for regular words
    args[arg_index++] = tokens[i];
  }

  args[arg_index] = NULL;
  *argc = arg_index;

  return PARSER_SUCCESS;
}

int tokenizer(char* input, char** tokens) {
  int token_index = 0;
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
          tokens[token_index++] = strdup(current);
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
      tokens[token_index++] = strdup(current);
    }

    tokens[token_index] = NULL;
    return token_index;

}

InputResult capture_input(InputBuffer *input_buffer) {
  if (fgets(input_buffer->buffer, input_buffer->buffer_length, stdin) == NULL) {
    return INPUT_CAPTURE_ERROR;
  }
  input_buffer->buffer[strlen(input_buffer->buffer) - 1] = '\0';
  
  char* tokens[MAX_TOKENS];
  char* args[MAX_TOKENS];
  int argc;
  RedirectionData redirs[MAX_REDIRS];
  bool hasRedirs = false;

  int tokenc = tokenizer(input_buffer->buffer, tokens);

  switch (parser(tokens, tokenc, args, &argc, redirs, &hasRedirs)) {
    case PARSER_SUCCESS:
      if (hasRedirs) {
        pid_t pid = fork();

        if (pid == 0) {
          for(int i = 0; i < MAX_REDIRS; i++) {
            if(redirs[i].active) {
              int file_des = open(redirs[i].filename, redirs[i].flags, 0644);

              if (file_des < 0) {
                perror("shell: file");
                exit(EXIT_FAILURE);
              }

              if (dup2(file_des, redirs[i].fd_to_redirect) < 0) {
                perror("shell: dup2");
                exit(EXIT_FAILURE);
              }

              close(file_des);
            }       
          }

          // execute command here.
          executer(args, argc);

          // either executer failed or finished.
          exit(EXIT_FAILURE);

        }
        else if (pid > 0) {
          waitpid(pid, NULL, 0);
        }
        else {
          perror("shell: fork");
        }
      }

      else {
        executer(args, argc);
      }

      break;
    case PARSER_ERR_OPERATOR_NO_OPERAND:
      fprintf(stderr, "I think there is no filename supplied.\n");
      break;
    case PARSER_SYNTAX_ERROR_HANDLED:
      break;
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
      break;
    }
  }
  free(input_buffer->buffer);
  free(input_buffer);

  return EXIT_SUCCESS;
}