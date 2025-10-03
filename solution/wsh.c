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
  //printf("Free\n");
}

/**
 * @Brief Cleanly exit the shell after freeing resources
 *
 * @param return_code The exit code to return
 */
void clean_exit(int return_code)
{
  //printf("Exit\n");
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

/**
 * @Brief Batch mode: read commands from script file line by line
 * execute each command and repeat until EOF
 *
 * @param script_file Path to the script file
 * @return EXIT_SUCCESS(0) on success, EXIT_FAILURE(1) on error
 */

//function to check and remove alias in the first position.
//No chaining of aliases
void remove_alias(char ** argv, int argc)
{
  if(alias_hm != NULL)
  {
    if(hm_get(alias_hm,argv[0]) != NULL)
    {

      // get the aliased command from the alias hash map
      char* alias_cmd  = hm_get(alias_hm, argv[0]);
      char**alias_args = malloc(MAX_ARGS * sizeof(char*));
      int alias_argc;

      //parse the alias command
      parseline_no_subst(alias_cmd, alias_args, &alias_argc);

      //alias is not a no-op
      if(alias_argc > 0)
      {
        //shift everything to the right to accomodate the alias
        //nothing else in cmd is implicitly handled 
        for(int i = argc-1; i >= 1; i--)
        {
          argv[i + alias_argc - 1] = argv[i];
        }
        for(int i = 0; i < alias_argc; i++)
        {
          argv[i] = strdup(alias_args[i]);
        }
        argv[argc + alias_argc - 1] = NULL;
      }
      else
      {
        // while the first position is a no-op shift everything to the left
        while ((argc > 0) && argv[0] != NULL && (hm_get(alias_hm, argv[0]) != NULL) && (strcmp(hm_get(alias_hm, argv[0]), "") == 0))
        {
          for (int i = 0; i < argc - 1; i++)
            argv[i] = argv[i + 1];
          argc--;
        }
        if (argc > 0)
          argv[argc] = NULL;
      }

      for(int i = 0; i < alias_argc; i++)
      {
        free(alias_args[i]);
      }
      free(alias_args);
    }
  }
}

//Returns 0 for builtin
//Returns 1 for external in path
//Returns 2 for external with absolute or relative path
//Returns -1 for not found. 
int check_cmd(char * cmd)

{
  if(!strcmp(cmd,"exit") || !strcmp(cmd,"alias") || !strcmp(cmd,"unalias") || !strcmp(cmd,"which") || !strcmp(cmd,"path") || !strcmp(cmd,"cd") || !strcmp(cmd,"history"))
    return 0;
  if(cmd[0] == '\'')
  {
    fprintf(stderr, MISSING_CLOSING_QUOTE);
    return -1;
  }
  if(cmd[0] == '.' || cmd[0] == '/')
  {
    if(access(cmd, X_OK) == 0)
    {
      return 2;
    }
    else
    {
      //printf("DOINK \n");
      fprintf(stderr, CMD_NOT_FOUND, cmd);
      return -1;
    }
  }
  else
  {
    char *path_env = getenv("PATH");
    char *path = strdup(path_env);   // make a writable copy
    if(path == NULL || !strcmp(path,""))
    {
      fprintf(stderr, EMPTY_PATH);
      free(path);
      return -1;
    }
    char * token;
    token = strtok(path, ":");
    char * exe_path = NULL;

    while(token != NULL){
      exe_path = malloc(strlen(token) + strlen(cmd) + 2);

      strcpy(exe_path,token); // /bin
      strcat(exe_path,"/");   // /bin/
      strcat(exe_path,cmd); // /bin/ls

      if(access(exe_path, X_OK) == 0){
        free(exe_path);
        free(path);
        return 1;
      }
      token = strtok(NULL, ":");
      free(exe_path);
    }
    fprintf(stderr, CMD_NOT_FOUND, cmd);
    free(path);
    return -1;
  }
  
}

//built ins return 0 for success except exit which returns 2, else return 1
int exec_builtin(char ** argv, int argc)
{
  if(strcmp(argv[0], "alias") == 0)
  {
    if(argc == 1)
    {
      hm_print_sorted(alias_hm);
      fflush(stdout);
      return 0;
    }
    else if(argc >= 5 || argc < 3 || strcmp(argv[2],"="))
    {
      fprintf(stderr,INVALID_ALIAS_USE);
      return 1;
    }
    else
    {
      if(argc == 3)
        hm_put(alias_hm, argv[1], "");
      else
        hm_put(alias_hm, argv[1], argv[3]);
      return 0;
    }
  }
  else if(strcmp(argv[0], "unalias") == 0){

    if(argc != 2)
    {
      fprintf(stderr, INVALID_UNALIAS_USE);
      return 1;
    }
    else
    {
      hm_delete(alias_hm, argv[1]);
      return 0;
    }

  }
  else if(strcmp(argv[0],"which") == 0){

    if(argc != 2)
    {
      fprintf(stderr, INVALID_WHICH_USE);
      return 1;
    }
    else if(hm_get(alias_hm, argv[1]) != NULL)
    {
      fprintf(stdout, WHICH_ALIAS, argv[1], hm_get(alias_hm, argv[1]));
      return 0;
    }
    else if(!strcmp(argv[1],"exit") || !strcmp(argv[1],"alias") || !strcmp(argv[1],"unalias") || !strcmp(argv[1],"which") || !strcmp(argv[1],"path") || !strcmp(argv[1],"cd") || !strcmp(argv[1],"history"))
    {
      fprintf(stdout, WHICH_BUILTIN, argv[1]);
      return 0;
    }
    else if(access(argv[1],X_OK) == 0)
    {
      fprintf(stdout, WHICH_EXTERNAL, argv[1], argv[1]);
      fflush(stdout);
      return 0;
    }
    else
    {
      int in_path = 0;
      char * path = getenv("PATH");
      if(path == NULL || !strcmp(path,""))
      {
        fprintf(stderr, EMPTY_PATH);
        return 1;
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
        token = strtok(NULL, ":");
      }
      if(in_path)
      {
        fprintf(stdout, WHICH_EXTERNAL, argv[1], exe_path);
        fflush(stdout);
        return 0;
      }
      else
      {
        fprintf(stdout, WHICH_NOT_FOUND, argv[1]);
        fflush(stdout);
        return 1;
      }
      free(exe_path);
      return 1;
    }
  }
  else if(strcmp(argv[0],"history") == 0)
  {
    if(argc == 1)
    {
      da_print(history_arr);
      fflush(stdout);
      return 0;
    }
    else if(argc == 2)
    {
      char *endptr;
      long val = strtol(argv[1], &endptr, 10);
      unsigned int index = 0;
      if(val > 0) {index = val;}
      if(*endptr != '\0' || index > history_arr->size || index == 0)
      {
        fprintf(stderr, HISTORY_INVALID_ARG);
        return 1;
      }
      else if(index > 0)
      {

        fprintf(stdout,"%s",da_get(history_arr, index-1));
        return 0;
      }
    }
    else
    {
      fprintf(stderr, INVALID_HISTORY_USE);
      return 1;
    }
  }
  else if(strcmp(argv[0],"path") == 0)
  {
    if(argc > 2)
    {
      fprintf(stderr,INVALID_PATH_USE);
      return 1;
    }
    else if(argc == 1)
    {
      fprintf(stdout, "%s\n", getenv("PATH"));
      fflush(stdout);
      return 0;
    }
    else
    {
      setenv("PATH", argv[1], 1);
      return 0;
    }
  }
  else if(strcmp(argv[0],"cd") == 0)
  {
    if(argc > 2)
    {
      fprintf(stderr, INVALID_CD_USE);
      return 1;
    }
    else if(argc == 1)
    {
      if(getenv("HOME") == NULL)
      {
        fprintf(stderr, CD_NO_HOME);
        return 1;
      }
      else
      {
        int s = chdir(getenv("HOME"));
        if(s == -1)
          return 1;
        else
          return 0;
      }
    }
    else
    {
      if(chdir(argv[1]) == -1)
      {
        perror("cd");
        return 1;
      }
      else
      {
        return 0;
      }
    }
  }
  else if(strcmp(argv[0],"exit") == 0)
  {
    if(argc > 1)
      {
        fprintf(stderr, INVALID_EXIT_USE);
        return 1;
      }
      else
      {
        return 2;
      }
  }
  return 1;
}


//If exec fails return and close the file, always returns 1 FAILURE
int exec_external(char ** argv)
{
  char *path_env = getenv("PATH");
  char *path = strdup(path_env);   // make a writable copy
  //printf("%s:%s\n",argv[0],path);
  if(argv[0][0] != '.' && argv[0][0] != '/')
  {
    char * token;
    token = strtok(path, ":");
    char * exe_path = NULL;
    while(token != NULL){
      exe_path = malloc(strlen(token) + strlen(argv[0]) + 2);
      strcpy(exe_path,token); // /bin
      strcat(exe_path,"/");   // /bin/
      strcat(exe_path,argv[0]); // /bin/ls
      if(access(exe_path,X_OK) == 0)
      {
        execv(exe_path,argv);
      }
      token = strtok(NULL, ":");
    }
    return 1;
  }
  else
  {
    execv(argv[0], argv);
    return 1;
  }
  free(path);
  return 1;
}

void interactive_main(void)
{
  // TODO: Implement interactive mode here
  char *cmdline = malloc(MAX_LINE * sizeof(char)); 
  char **argv   = malloc(MAX_ARGS * sizeof(char*));
  int argc;
  int status;
  while(1) {

    //wsh> //
    printf("%s",PROMPT);
    fflush(stdout);

    //get the command and check if fgets failed
    if(fgets(cmdline, MAX_LINE, stdin) == NULL){
      perror("fgets");
    }
    else{
      parseline_no_subst(cmdline, argv, &argc);

      //check the number of pipes in the current command
      int num_pipes = 0;
      for(int i = 0; i < argc; i++)
      {
        if(strcmp(argv[i],"|") == 0)
          num_pipes++;
      }

      int num_commands = num_pipes + 1;

      char ** commands = malloc(num_commands * sizeof(char*));

      char * cmdline_copy = strdup(cmdline);
      char * copy_ptr = cmdline_copy;
      char * command_token;
      int command_idx = 0;
      int empty_pipe_segment = 0;
      int invalid_pipe_segment = 0;

      //seperate the command for individual pipes
      //skip leading spaces, tabs, hanndle for when just a pipe in the end
      while((command_token = strsep(&copy_ptr,"|")) != NULL)
      {
        while (*command_token == ' ' || *command_token == '\t' || *command_token == '\n')
          command_token++;
        if (*command_token == '\0') {
            empty_pipe_segment = 1;
            fprintf(stderr, EMPTY_PIPE_SEGMENT);
            rc = EXIT_FAILURE;
            break;
        }
        char ** pipe_argv = malloc(MAX_ARGS * sizeof(char*));
        int pipe_argc;
        parseline_no_subst(command_token, pipe_argv, &pipe_argc);
        if(num_pipes > 0)
        {
          if(check_cmd(pipe_argv[0]) == -1){
            //fprintf(stderr, CMD_NOT_FOUND, command_token);
            invalid_pipe_segment = 1;
          }
        }
        commands[command_idx++] = strdup(command_token);
      }
      free(cmdline_copy);

      if(empty_pipe_segment == 1 || invalid_pipe_segment == 1)
        continue;
      else if(num_pipes > 0)
        rc = 0; //valid pipe cmd

      //end - check the number of pipes in the current command
      if(num_pipes == 0)
      {
        remove_alias(argv, argc);

        int check_cmd_rc = check_cmd(argv[0]);

        if(check_cmd_rc == -1)
        {
          rc = EXIT_FAILURE;
          continue;
        }
        else if(check_cmd_rc == 0)
        {
          int exec_builtin_rc = exec_builtin(argv, argc);
          if(exec_builtin_rc == 2)
          {
            free(cmdline);
            for(int i = 0; i < argc; i++)
            {
              free(argv[i]);
            }
            free(argv);
            clean_exit(rc);
          }
          else if(exec_builtin_rc == 1)
          {
            rc = EXIT_FAILURE;
          }
          else
          {
            rc = EXIT_SUCCESS;
          }
        }
        else
        {
          rc = EXIT_SUCCESS;
          int fork_rc = fork();
          
          if(fork_rc == 0)
          {
            if(exec_external(argv) == 1){
              exit(EXIT_FAILURE);
            }
          }
          else
          {
            while(wait(NULL) != -1);
          }
        }
      }
      else
      {
        int ** pipefd = malloc(sizeof(int*)*num_pipes);
        for(int i = 0; i < num_pipes; i++)
        {
          pipefd[i] = malloc(sizeof(int) * 2);
        }
        for(int i = 0; i < num_pipes; i++)
        {
          if(pipe(pipefd[i]))
          {
            rc = EXIT_FAILURE;
          }
        }
        for(int i = 0; i < num_commands; i++){
          int pipe_fork_rc = fork();
          if(pipe_fork_rc == 0){

            //this child's command
            char * pipe_cmd = strdup(commands[i]);
            char **pipe_argv= malloc(MAX_ARGS * sizeof(char*));
            int pipe_argc;

            if(i != 0)
            {
              //make stdin of this process point to prev pipe read end
              dup2(pipefd[i-1][0], STDIN_FILENO);
            }
            if(i != num_commands - 1)
            {
              //make stdin of this process point to prev pipe read end
              dup2(pipefd[i][1], STDOUT_FILENO);
            }
            for (int j = 0; j < num_pipes; j++) {
              close(pipefd[j][0]);
              close(pipefd[j][1]);
            }
            //parse the pipe cmd
            parseline_no_subst(pipe_cmd, pipe_argv, &pipe_argc);

            //remove aliases in first position
            remove_alias(pipe_argv, pipe_argc);

            int check_pipe_cmd_rc = check_cmd(pipe_argv[0]);

            if(check_pipe_cmd_rc == 0)
            {
              int built_in_rc = exec_builtin(pipe_argv, pipe_argc);
              if(built_in_rc == 0 || built_in_rc == 2)
                exit(EXIT_SUCCESS);
              else
                exit(EXIT_FAILURE);
            }
            else
            {
              exec_external(pipe_argv);
            }
          }
        }
        for (int j = 0; j < num_pipes; j++) {
          close(pipefd[j][0]);
          close(pipefd[j][1]);
        }
        while(wait(&status) != -1);
        for(int i = 0; i < argc; i++)
        {
        free(argv[i]);
        }
        free(argv);
      }
    }
    da_put(history_arr, cmdline);
  }
}

int batch_main(const char *script_file)
{
  FILE* batch_file;
  batch_file = fopen(script_file, "r");
  int status = 0;
  int batch_rc = 0;

  if (batch_file == NULL)
  {
    perror("fopen");
    clean_exit(EXIT_FAILURE);
  }

  char *cmdline = malloc(MAX_LINE * sizeof(char));
  while(fgets(cmdline, MAX_LINE, batch_file) != NULL){
    
    char **argv   = malloc(MAX_ARGS * sizeof(char*));
    int argc;

    parseline_no_subst(cmdline, argv, &argc);

    //check the number of pipes in the current command
    int num_pipes = 0;
    for(int i = 0; i < argc; i++)
    {
      if(strcmp(argv[i],"|") == 0)
        num_pipes++;
    }

    int num_commands = num_pipes + 1;

    char ** commands = malloc(num_commands * sizeof(char*));

    char * cmdline_copy = strdup(cmdline);
    char * copy_ptr = cmdline_copy;
    char * command_token;
    int command_idx = 0;
    int empty_pipe_segment = 0;
    int invalid_pipe_segment = 0;

    //seperate the command for individual pipes
    //skip leading spaces, tabs, hanndle for when just a pipe in the end
    while((command_token = strsep(&copy_ptr,"|")) != NULL)
    {
      while (*command_token == ' ' || *command_token == '\t' || *command_token == '\n')
        command_token++;
      if (*command_token == '\0') {
          empty_pipe_segment = 1;
          fprintf(stderr, EMPTY_PIPE_SEGMENT);
          batch_rc = EXIT_FAILURE;
          break;
      }
      char ** pipe_argv = malloc(MAX_ARGS * sizeof(char*));
      int pipe_argc;
      parseline_no_subst(command_token, pipe_argv, &pipe_argc);
      if(num_pipes > 0)
      {
        if(check_cmd(pipe_argv[0]) == -1){
          //fprintf(stderr, CMD_NOT_FOUND, command_token);
          invalid_pipe_segment = 1;
        }
      }
      commands[command_idx++] = strdup(command_token);
      for(int i = 0; i < pipe_argc; i++)
      {
        free(pipe_argv[i]);
      }
      free(pipe_argv);
    }

    free(cmdline_copy);

    //Do not process if we have an empty pipe segment or invalid pipe
    if(empty_pipe_segment == 1 || invalid_pipe_segment == 1)
      continue;
    else if(num_pipes > 0)
      batch_rc = 0; //valid pipe cmd

    //end - check the number of pipes in the current command

    //normal execution i.e a single command
    if(num_pipes == 0)
    {
      remove_alias(argv, argc);

      int check_cmd_rc = check_cmd(argv[0]);

      if(check_cmd_rc == -1)
      {
        batch_rc = EXIT_FAILURE;
        for(int i = 0; i < num_commands; i++)
        {
          free(commands[i]);
        }
        free(commands);
        for(int i = 0; i < argc; i++)
        {
          free(argv[i]);
        }
        free(argv);
        continue;
      }
      else if(check_cmd_rc == 0)
      {
        int exec_builtin_rc = exec_builtin(argv, argc);
        if(exec_builtin_rc == 2)
        {
          free(cmdline);
          for(int i = 0; i < argc; i++)
          {
            free(argv[i]);
          }
          free(argv);
          for(int i = 0; i < num_commands; i++)
          {
            free(commands[i]);
          }
          free(commands);
          fclose(batch_file);
          clean_exit(batch_rc);
        }
        else if(exec_builtin_rc == 1)
        {
          batch_rc = EXIT_FAILURE;
        }
        else
        {
          batch_rc = EXIT_SUCCESS;
        }
      }
      else
      {
        batch_rc = EXIT_SUCCESS;
        int fork_rc = fork();
        
        if(fork_rc == 0)
        {
          if(exec_external(argv) == 1){
            fclose(batch_file);
            exit(EXIT_FAILURE);
          }
        }
        else
        {
          while(wait(NULL) != -1);
        }
      }
    }
    else
    {
      int ** pipefd = malloc(sizeof(int*)*num_pipes);
      for(int i = 0; i < num_pipes; i++)
      {
        pipefd[i] = malloc(sizeof(int) * 2);
      }
      for(int i = 0; i < num_pipes; i++)
      {
        if(pipe(pipefd[i]))
        {
          batch_rc = EXIT_FAILURE;
        }
      }
      for(int i = 0; i < num_commands; i++){
        int pipe_fork_rc = fork();
        if(pipe_fork_rc == 0){
          //this child's command
          char * pipe_cmd = strdup(commands[i]);
          char **pipe_argv= malloc(MAX_ARGS * sizeof(char*));
          int pipe_argc;

          if(i != 0)
          {
            //make stdin of this process point to prev pipe read end
            dup2(pipefd[i-1][0], STDIN_FILENO);
          }
          if(i != num_commands - 1)
          {
            //make stdin of this process point to prev pipe read end
            dup2(pipefd[i][1], STDOUT_FILENO);
          }
          for (int j = 0; j < num_pipes; j++) {
            close(pipefd[j][0]);
            close(pipefd[j][1]);
          }
          //parse the pipe cmd
          parseline_no_subst(pipe_cmd, pipe_argv, &pipe_argc);

          //remove aliases in first position
          remove_alias(pipe_argv, pipe_argc);

          int check_pipe_cmd_rc = check_cmd(pipe_argv[0]);

          if(check_pipe_cmd_rc == 0)
          {
            int built_in_rc = exec_builtin(pipe_argv, pipe_argc);
            if(built_in_rc == 0 || built_in_rc == 2){
              fclose(batch_file);
              free(pipe_cmd);
              for(int i = 0; i < pipe_argc; i++)
              {
                free(pipe_argv[i]);
              }
              free(pipe_argv);
              exit(EXIT_SUCCESS);
            }
            else
              exit(EXIT_FAILURE);
          }
          else
          {
            exec_external(pipe_argv);
          }
        }
      }
      for (int j = 0; j < num_pipes; j++) {
        close(pipefd[j][0]);
        close(pipefd[j][1]);
      }
      while(wait(&status) != -1);
      for(int i = 0; i < num_pipes; i++)
      {
        free(pipefd[i]);
      }
      free(pipefd);
    }
  da_put(history_arr, cmdline);
  for(int i = 0; i < num_commands; i++)
  {
    free(commands[i]);
  }
  free(commands);
  for(int i = 0; i < argc; i++)
  {
    free(argv[i]);
  }
    free(argv);
  }
  fclose(batch_file);
  free(cmdline);
  wsh_free();
  return batch_rc;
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
