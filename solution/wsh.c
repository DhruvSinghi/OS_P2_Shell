#include "wsh.h"
#include "dynamic_array.h"
#include "utils.h"
#include "hash_map.h"

#include <stdio.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

int rc;
HashMap *alias_hm = NULL;
DynamicArray *history_arr = NULL;
/***************************************************
 * Helper Functions
 ***************************************************/
/**
 * @Brief Free any allocated global resources
 */
void wsh_free(void)
{
  // Free any allocated resources here
  if (alias_hm != NULL) { hm_free(alias_hm); alias_hm = NULL; }
  if (history_arr != NULL) {da_free(history_arr); history_arr = NULL;}
}

/**
 * @Brief Cleanly exit the shell after freeing resources
 *
 * @param return_code The exit code to return
 */
void clean_exit(int return_code)
{
  wsh_free();
  exit(return_code);
}

/**
 * @Brief Print a warning message to stderr and set the return code
 *
 * @param msg The warning message format string
 * @param ... Additional arguments for the format string
 */
void wsh_warn(const char *msg, ...)
{
  va_list args;
  va_start(args, msg);

  vfprintf(stderr, msg, args);
  va_end(args);
  rc = EXIT_FAILURE;
}

/**
 * @Brief Main entry point for the shell
 *
 * @param argc Number of arguments
 * @param argv Array of argument strings
 * @return
 */
int main(int argc, char **argv)
{
  alias_hm = hm_create();
  history_arr = da_create(0);
  setenv("PATH", "/bin", 1);
  if (argc > 2)
  {
    wsh_warn(INVALID_WSH_USE);
    return EXIT_FAILURE;
  }
  switch (argc)
  {
    case 1:
      interactive_main();
      break;
    case 2:
      rc = batch_main(argv[1]);
      break;
    default:
      break;
  }
  wsh_free();
  return rc;
}
/***************************************************
 * Modes of Execution
 ***************************************************/

/**
 * @Brief Interactive mode: print prompt and wait for user input
 * execute the given input and repeat
 */
void interactive_main(void)
{
  // TODO: Implement interactive mode here
  char *cmdline = malloc(MAX_LINE * sizeof(char)); 
  char **argv   = malloc(MAX_ARGS * sizeof(char*));
  int argc;
  while(1) {

    //wsh> //
    printf("%s",PROMPT);


    //get the command and check if fgets failed
    if(fgets(cmdline, MAX_LINE, stdin) == NULL){
      perror("fgets");
    }

    parseline_no_subst(cmdline, argv, argc);

    int num_pipes;

    

    else{

      //parse the commandline -> populates argv and argc
      parseline_no_subst(cmdline, argv, &argc);

      //check for alias in first position
      if(alias_hm != NULL)
      {
        while(hm_get(alias_hm,argv[0]) != NULL)
        {
          // printf("Hello\n");
          // fflush(stdout);
          char* alias_cmd  = hm_get(alias_hm, argv[0]);
          char**alias_args = malloc(MAX_ARGS * sizeof(char*));
          int alias_argc;

          //parse the alias command
          parseline_no_subst(alias_cmd, alias_args, &alias_argc);

          //alias is not a no-op
          if(alias_argc > 0){
            // printf("Hello 2\n");
            // fflush(stdout);
            //shift everything to the right to accomodate the alias
            //nothing else in cmd is implicitly handled 
            for(int i = argc-1; i >= 1; i--)
            {
              argv[i + alias_argc - 1] = argv[i];
            }
            for(int i = 0; i < alias_argc; i++)
            {
              argv[i] = alias_args[i];
            }
            argv[argc + alias_argc - 1] = NULL;
          }

          free(alias_args);
        }
      }
      // for(int i = 0; i < argc; i++){
      //   printf("%s ",argv[i]);
      //   fflush(stdout);
      // }
      // printf("\n");
      //check if command is given with a absolute or relative path
      if(argv[0][0] != '.' || argv[0][0] != '/'){
        //check if in path
        char * path = getenv("PATH");
        if(path == NULL || !strcmp(path,""))
        {
          fprintf(stderr, EMPTY_PATH);
        }
        char * token;
        token = strtok(path, ":");
        //printf("%s 0",token);
        char * exe_path = NULL;
        while(token != NULL){
          //printf("%s 1",token);
          //fflush(stdout);
          //space to hold executable path
          exe_path = malloc(strlen(token) + strlen(argv[0]) + 2);

          strcpy(exe_path,token); // /bin
          strcat(exe_path,"/");   // /bin/
          strcat(exe_path,argv[0]); // /bin/ls
          //printf("%s",exe_path);

          //found an executable in the path
          if(access(exe_path,X_OK) == 0)
          {
            //fork a process to execute
            int fork_rc = fork();

            if(fork_rc < 0){
              perror("fork");
            }
            else if(fork_rc == 0){

              //in child process, execute
              execv(exe_path,argv);

              //ERROR CASE as never returns

            }
            else
            {
              wait(NULL);
            }
          }
          //otherwise seach till end of path
          token = strtok(NULL, ":");
          //printf("%s 2",token);
        }
        
        //check for builtin
        if(strcmp(argv[0], "alias") == 0)
        {
          if(argc == 1)
          {
            hm_print_sorted(alias_hm);
            rc = EXIT_SUCCESS;
          }
          else if(argc >= 5 || argc < 3 || strcmp(argv[2],"="))
          {
            fprintf(stderr,"Incorrect usage of alias. Correct format: alias name = 'command'\n");
            rc = EXIT_FAILURE;
          }
          else
          {
            hm_put(alias_hm, argv[1], argv[3]);
            rc = EXIT_SUCCESS;
          }
        }
        else if(strcmp(argv[0], "unalias") == 0){

          if(argc != 2)
          {
            fprintf(stderr, "Incorrect usage of unalias. Correct format: unalias name\n");
            rc = EXIT_FAILURE;
          }
          else
          {
            hm_delete(alias_hm, argv[1]);
            rc = EXIT_SUCCESS;
          }

        }
        else if(strcmp(argv[0],"which") == 0){

          if(argc != 2)
          {
            fprintf(stderr, INVALID_WHICH_USE);
            rc = EXIT_FAILURE;
          }
          else if(hm_get(alias_hm, argv[1]) != NULL)
          {
            fprintf(stdout, WHICH_ALIAS, argv[1], hm_get(alias_hm, argv[1]));
            rc = EXIT_SUCCESS;
          }
          else if(!strcmp(argv[1],"exit") || !strcmp(argv[1],"alias") || !strcmp(argv[1],"unalias") || !strcmp(argv[1],"which") || !strcmp(argv[1],"path") || !strcmp(argv[1],"cd") || !strcmp(argv[1],"history"))
          {
            fprintf(stdout, WHICH_BUILTIN, argv[1]);
            rc = EXIT_SUCCESS;
          }
          else if(access(argv[1],X_OK) == 0)
          {
            fprintf(stdout, WHICH_EXTERNAL, argv[1], argv[1]);
            rc = EXIT_SUCCESS;
          }
          else
          {
            int in_path = 0;
            char * path = getenv("PATH");
            if(path == NULL || !strcmp(path,""))
            {
              fprintf(stderr, EMPTY_PATH);
              rc = EXIT_FAILURE;
            }
            char * token;
            token = strtok(path, ":");
            char * exe_path = NULL;
            while(token != NULL){
              exe_path = malloc(strlen(token) + strlen(argv[0]) + 2);
              strcpy(exe_path,token); // /bin
              strcat(exe_path,"/");   // /bin/
              strcat(exe_path,argv[1]); // /bin/ls
              //found an executable in the path
              if(access(exe_path,X_OK) == 0)
              {
                in_path = 1;
                break;
              }
            }
            if(in_path)
            {
              fprintf(stdout, WHICH_EXTERNAL, argv[1], exe_path);
              rc = EXIT_SUCCESS;
            }
            else
            {
              fprintf(stderr, WHICH_NOT_FOUND, argv[1]);
              rc = EXIT_FAILURE;
            }
            free(exe_path);
          }
        }
        else if(strcmp(argv[0],"history") == 0)
        {
          if(argc == 1)
          {
            da_print(history_arr);
            rc = EXIT_SUCCESS;
          }
          else if(argc == 2)
          {
            char *endptr;
            long val = strtol(argv[1], &endptr, 10);
            unsigned int index = 0;
            if(val > 0) {index = val;}
            else {fprintf(stderr, HISTORY_INVALID_ARG);}
            if(*endptr != '\0' || index > history_arr->size)
            {
              fprintf(stderr, HISTORY_INVALID_ARG);
              rc = EXIT_FAILURE;
            }
            else
            {
              fprintf(stdout,"%s",da_get(history_arr, index-1));
              rc = EXIT_SUCCESS;
            }
          }
          else
          {
            fprintf(stderr, INVALID_HISTORY_USE);
            rc = EXIT_FAILURE;
          }
        }
        else if(strcmp(argv[0],"path") == 0)
        {
          if(argc > 2)
          {
            fprintf(stderr, INVALID_PATH_USE);
            rc = EXIT_FAILURE;
          }
          else if(argc == 1)
          {
            fprintf(stdout, "%s\n", getenv("PATH"));
            rc = EXIT_SUCCESS;
          }
          else
          {
            setenv("PATH", argv[1], 1);
            rc = EXIT_SUCCESS;
          }
        }
        else if(strcmp(argv[0],"cd") == 0)
        {
          if(argc > 2)
          {
            fprintf(stderr, INVALID_CD_USE);
            rc = EXIT_FAILURE;
          }
          else if(argc == 1)
          {
            if(getenv("HOME") == NULL)
            {
              fprintf(stderr, CD_NO_HOME);
              rc = EXIT_FAILURE;
            }
            else
            {
              rc = chdir(getenv("HOME"));
            }
          }
          else
          {
            if(chdir(argv[1]) == -1)
            {
              perror("cd");
              rc = EXIT_FAILURE;
            }
            else
            {
              rc = EXIT_SUCCESS;
            }
          }
        }
        else if(strcmp(argv[0],"exit") == 0)
        {
          if(argc > 1)
          {
            fprintf(stderr, INVALID_EXIT_USE);
            rc = EXIT_FAILURE;
          }
          else
          {
            free(cmdline);
            free(argv);
            free(exe_path);
            clean_exit(rc);
          }
        }
        else if(access(exe_path,X_OK)){
          fprintf(stderr, CMD_NOT_FOUND, argv[0]);
          rc = EXIT_FAILURE;
        }
      }
      else
      {
        int fork_rc = fork();
        if(fork_rc < 0){
          perror("fork");
        }
        else if(fork_rc == 0){
          execv(argv[0],argv);
          fprintf(stderr, EMPTY_PATH);
        }
        else
        {
          wait(NULL);
        }
      }
    }
    //update history
    da_put(history_arr, cmdline);
  }
}

/**
 * @Brief Batch mode: read commands from script file line by line
 * execute each command and repeat until EOF
 *
 * @param script_file Path to the script file
 * @return EXIT_SUCCESS(0) on success, EXIT_FAILURE(1) on error
 */

int batch_main(const char *script_file)
{
  // TODO: Implement batch mode here
  //printf("%s\n",script_file);
  FILE* batch_file;
  batch_file = fopen(script_file, "r");
  char * cmd_line;
  char** argv;
  int argc;
  if(batch_file == NULL)
    perror("fopen");
  else{
    cmd_line = malloc(MAX_LINE * sizeof(char)); 
    argv   = malloc(MAX_ARGS * sizeof(char*));
    while(fgets(cmd_line,MAX_LINE,batch_file) != NULL){
      int fork_rc = fork();
      if(fork_rc < 0){
        perror("fork");
      }
      else if(fork_rc == 0){
        parseline_no_subst(cmd_line, argv, &argc);
        char * path = getenv("PATH");
        char * token;
        token = strtok(path, ":");
        //printf("%s 0",token);
        char * exe_path = NULL;
        while(token != NULL){
          //printf("%s 1",token);
          //fflush(stdout);
          exe_path = malloc(strlen(token) + strlen(argv[0]) + 2);
          strcpy(exe_path,token);
          strcat(exe_path,"/");
          strcat(exe_path,argv[0]);
          //printf("%s",exe_path);
          if(access(exe_path,X_OK) == 0)
          {
            break;
          }
          token = strtok(NULL, ":");
          //printf("%s 2",token);
        }
        if(token == NULL){
          printf("Command not found or not executable: %s\n", argv[0]);
          clean_exit(1);
        }
        //printf("%s",exe_path);
        execv(exe_path,argv);
        free(exe_path);
      }
      else
      {
        wait(NULL);
      }
    }
    fclose(batch_file);
    free(argv);
    free(cmd_line);
  }
  return 0;
}

/***************************************************
 * Parsing
 ***************************************************/

/**
 * @Brief Parse a command line into arguments without doing
 * any alias substitutions.
 * Handles single quotes to allow spaces within arguments.
 *
 * @param cmdline The command line to parse
 * @param argv Array to store the parsed arguments (must be preallocated)
 * @param argc Pointer to store the number of parsed arguments
 */
void parseline_no_subst(const char *cmdline, char **argv, int *argc)
{
  if (!cmdline)
  {
    *argc = 0;
    argv[0] = NULL;
    return;
  }
  char *buf = strdup(cmdline);
  if (!buf)
  {
    perror("strdup");
    clean_exit(EXIT_FAILURE);
  }
  /* Replace trailing newline with space */
  const size_t len = strlen(buf);
  if (len > 0 && buf[len - 1] == '\n')
    buf[len - 1] = ' ';
  else
  {
    char *new_buf = realloc(buf, len + 2);
    if (!new_buf)
    {
      perror("realloc");
      free(buf);
      clean_exit(EXIT_FAILURE);
    }
    buf = new_buf;
    strcat(buf, " ");
  }

  int count = 0;
  char *p = buf;
  while (*p && *p == ' ')
    p++; /* skip leading spaces */

  while (*p)
  {
    char *token_start = p;
    char *token = NULL;
    if (*p == '\'')
    {
      token_start = ++p;
      token = strchr(p, '\'');
      if (!token)
      {
        /* Handle missing closing quote - Print `Missing closing quote` to stderr */
        wsh_warn(MISSING_CLOSING_QUOTE);
        free(buf);
        for (int i = 0; i < count; i++) free(argv[i]);
        *argc = 0;
        argv[0] = NULL;
        return;
      }
      *token = '\0';
      p = token + 1;
    }
    else
    {
      token = strchr(p, ' ');
      if (!token)
        break;
      *token = '\0';
      p = token + 1;
    }
    argv[count] = strdup(token_start);
    if (!argv[count]) {
      perror("strdup");
      for (int i = 0; i < count; i++) free(argv[i]);
      free(buf);
      clean_exit(EXIT_FAILURE);
    }
    count++;
    while (*p && (*p == ' '))
      p++;
  }
  argv[count] = NULL;
  *argc = count;
  free(buf);
}
