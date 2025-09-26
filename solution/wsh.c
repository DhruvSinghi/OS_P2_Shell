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
void interactive_main(void)
{
  // TODO: Implement interactive mode here
  char *cmdline = malloc(MAX_LINE * sizeof(char)); 
  char **argv   = malloc(MAX_ARGS * sizeof(char*));
  int argc;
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
              for(int i = argc-1; i >= 1; i--)
                  argv[i + alias_argc - 1] = argv[i];
              for(int i = 0; i < alias_argc; i++)
                  argv[i] = alias_args[i];
              argv[argc + alias_argc - 1] = NULL;
            }
            else
            {
              while((argc > 0) && argv[0] != NULL && (strcmp(hm_get(alias_hm,argv[0]), "") == 0))
              {
                  for(int i = 0; i < argc - 1; i++)
                    argv[i] = argv[i+1];
                  argc--;
              }
              if(argc > 0)
                  argv[argc] = NULL;
            }
            free(alias_args);
          }
        }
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
          if(argc == 3)
            hm_put(alias_hm, argv[1], "");
          else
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
          else if(index > 0)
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
          //printf("Hello I am exiting\n");
          //fflush(stdout);
          free(cmdline);
          free(argv);
          clean_exit(rc);
          break;
        }
      }
      else
      {
        char* main_cmdline = strdup(cmdline);
        char **main_argv   = malloc(MAX_ARGS * sizeof(char*));
        int main_argc;

        parseline_no_subst(main_cmdline, main_argv, &main_argc);
        //count for number of pipes
        int num_pipes = 0;
        for(int i = 0; i < main_argc; i++)
        {
          if(strcmp(main_argv[i],"|") == 0)
            num_pipes++;
        }

        int num_commands = num_pipes + 1;
        //printf("num_commands = %d\n", num_commands);

        char ** commands = malloc(sizeof(char*)*num_commands);

        //create a copy as strtok is destructive
        char * main_cmdline_copy = strdup(main_cmdline);
        char * copy_ptr = main_cmdline_copy;
        char * command_token; // = strtok(main_cmdline_copy, "|");
        int command_idx = 0;
        int empty_pipe_segment = 0;
        while((command_token = strsep(&copy_ptr,"|")) != NULL)
        {
            //printf("command:%shello", command_token);
            if (strcmp(command_token, " ") == 0 || strcmp(command_token, "\n") == 0) {
              //printf("Empyty command: %s\n", command_token);
              empty_pipe_segment = 1;
              fprintf(stderr, EMPTY_PIPE_SEGMENT);
              rc = EXIT_FAILURE;
              break;
            }
          commands[command_idx++] = strdup(command_token);
          //command_token = strtok(NULL, "|");
        }
        //printf("command_idx = %d\n", command_idx);
        free(main_cmdline_copy);
        //printf("empty_pipe_statement:%d \n",empty_pipe_segment);
        if(empty_pipe_segment == 1)
          continue;
        // for(int i = 0; i < num_commands; i++)
        // {
        //   printf("%s\n",commands[i]);
        // }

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
            char * cmdline = strdup(commands[i]);
            char **argv = malloc(MAX_ARGS * sizeof(char*));
            int argc;

            // printf("%s\n",cmdline);
            // fflush(stdout);

            if(i != 0)
            {   
              //make stdin of this process point to prev pipe read end
              dup2(pipefd[i-1][0], STDIN_FILENO);
            }
            if(i != num_commands - 1)
            {
              //make stdout of this process point to next pipe write end
              dup2(pipefd[i][1], STDOUT_FILENO);
            }

            //close all pipes
            //Important as dup2 -> after dup2 both stdin/stdout for that process and pipefd are pointing to same 
            //end. So process will think there are more writers to this end and it will wait indefinitely. 
            for (int j = 0; j < num_pipes; j++) {
              // printf("%s\n 3",cmdline);
              // fflush(stdout);
              close(pipefd[j][0]);
              close(pipefd[j][1]);
            }
            //parse the commandline -> populates argv and argc
            parseline_no_subst(cmdline, argv, &argc);

            //check for alias in first position
            if(alias_hm != NULL)
            {
              if(hm_get(alias_hm,argv[0]) != NULL)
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
                else
                {
                    while ((argc > 0) && argv[0] != NULL && (hm_get(alias_hm, argv[0]) != NULL) && (strcmp(hm_get(alias_hm, argv[0]), "") == 0))
                    {
                      for (int i = 0; i < argc - 1; i++)
                        argv[i] = argv[i + 1];
                      argc--;
                    }
                    if (argc > 0)
                      argv[argc] = NULL;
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
            if(argv[0][0] != '.' && argv[0][0] != '/'){
              //check if in path
              // fprintf(stdout, "from the if: %s\n", argv[0]);
              // fflush(stdout);
              char * path = getenv("PATH");
              if(path == NULL || !strcmp(path,""))
              {
                fprintf(stderr, EMPTY_PATH);
                fflush(stderr);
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
                // printf("%s\n",exe_path);
                // fflush(stdout);

                //found an executable in the path
                if(access(exe_path,X_OK) == 0)
                {
                  //fork a process to execute
                  // int fork_rc = fork();

                  // if(fork_rc < 0){
                  //   perror("fork");
                  // }
                  // else if(fork_rc == 0){

                  //   // printf("%s\n",exe_path);
                  //   // fflush(stdout);
                  //   //in child process, execute
                  //   execv(exe_path,argv);

                  //   //ERROR CASE as never returns

                  // }
                  // else
                  // {
                  //   // for (int j = 0; j < num_pipes; j++) {
                  //   //   close(pipefd[j][0]);
                  //   //   close(pipefd[j][1]);
                  //   // }
                  //   wait(NULL);
                  // }

                  execv(exe_path,argv);
                }
                //otherwise seach till end of path
                token = strtok(NULL, ":");
                //printf("%s 2",token);
              }
              if(access(exe_path,X_OK)){
                rc = EXIT_FAILURE;
                fprintf(stderr, CMD_NOT_FOUND, argv[0]);
              }
            }
            else
            {
              if(access(argv[0],X_OK))
              {
                fprintf(stdout, "%s\n", argv[0]);
                rc = EXIT_FAILURE;
                fprintf(stderr,CMD_NOT_FOUND, argv[0]);
                //fflush(stderr);
              }
              else
              {
                rc = EXIT_SUCCESS;
                execv(argv[0], argv);
              }
            }
          }
        }
        for (int j = 0; j < num_pipes; j++) {
          close(pipefd[j][0]);
          close(pipefd[j][1]);
        }
        while(wait(NULL) != -1);
      }
    }
    //update history
    da_put(history_arr, cmdline);
    //printf("%s\n", main_cmdline);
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
  int status = 0;
  int batch_rc = 0;
  if(batch_file == NULL){
    // printf("In batch mode: \n");
    // fflush(stdout);
    perror("fopen");
    clean_exit(1);
  }
  else{
      char *cmdline = malloc(MAX_LINE * sizeof(char)); 
      while(fgets(cmdline, MAX_LINE, batch_file) != NULL){
      char **argv   = malloc(MAX_ARGS * sizeof(char*));
      int argc;
      // if (feof(batch_file)) {
      //   printf("DEBUG: EOF reached\n");
      //   break;
      // }
      
      parseline_no_subst(cmdline, argv, &argc);

      // printf("%s", argv[0]);
      // fflush(stdout);

      //check for alias in first position
        if(alias_hm != NULL)
        {
          if(hm_get(alias_hm,argv[0]) != NULL)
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
                argv[i] = strdup(alias_args[i]);
              }
              argv[argc + alias_argc - 1] = NULL;
            }
            else
              {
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

      if(strcmp(argv[0], "alias") == 0)
      {
        if(argc == 1)
        {
          hm_print_sorted(alias_hm);
          fflush(stdout);
          batch_rc = EXIT_SUCCESS;
        }
        else if(argc >= 5 || argc < 3 || strcmp(argv[2],"="))
        {
          fprintf(stderr,INVALID_ALIAS_USE);
          batch_rc = EXIT_FAILURE;
          //clean_exit(EXIT_SUCCESS);
        }
        else
        {
          if(argc == 3)
            hm_put(alias_hm, argv[1], "");
          else
            hm_put(alias_hm, argv[1], argv[3]);
          batch_rc =EXIT_SUCCESS;
        }
      }
      else if(strcmp(argv[0], "unalias") == 0){

        if(argc != 2)
        {
          fprintf(stderr, INVALID_UNALIAS_USE);
          batch_rc = EXIT_FAILURE;
        }
        else
        {
          hm_delete(alias_hm, argv[1]);
          batch_rc =EXIT_SUCCESS;
        }

      }
      else if(strcmp(argv[0],"which") == 0){

        if(argc != 2)
        {
          fprintf(stderr, INVALID_WHICH_USE);
          batch_rc = EXIT_FAILURE;
        }
        else if(hm_get(alias_hm, argv[1]) != NULL)
        {
          fprintf(stdout, WHICH_ALIAS, argv[1], hm_get(alias_hm, argv[1]));
          batch_rc =EXIT_SUCCESS;
        }
        else if(!strcmp(argv[1],"exit") || !strcmp(argv[1],"alias") || !strcmp(argv[1],"unalias") || !strcmp(argv[1],"which") || !strcmp(argv[1],"path") || !strcmp(argv[1],"cd") || !strcmp(argv[1],"history"))
        {
          fprintf(stdout, WHICH_BUILTIN, argv[1]);
          batch_rc =EXIT_SUCCESS;
        }
        else if(access(argv[1],X_OK) == 0)
        {
          fprintf(stdout, WHICH_EXTERNAL, argv[1], argv[1]);
          fflush(stdout);
          batch_rc = EXIT_SUCCESS;
        }
        else
        {
          int in_path = 0;
          char * path = getenv("PATH");
          if(path == NULL || !strcmp(path,""))
          {
            fprintf(stderr, EMPTY_PATH);
            batch_rc = EXIT_FAILURE;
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
            batch_rc = EXIT_SUCCESS;
          }
          else
          {
            fprintf(stdout, WHICH_NOT_FOUND, argv[1]);
            fflush(stdout);
            batch_rc = EXIT_SUCCESS;
          }
          free(exe_path);
        }
      }
      else if(strcmp(argv[0],"history") == 0)
      {
        if(argc == 1)
        {
          da_print(history_arr);
          fflush(stdout);
          batch_rc = EXIT_SUCCESS;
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
            batch_rc = EXIT_FAILURE;
          }
          else if(index > 0)
          {

            fprintf(stdout,"%s",da_get(history_arr, index-1));
            batch_rc = EXIT_SUCCESS;
          }
        }
        else
        {
          fprintf(stderr, INVALID_HISTORY_USE);
          batch_rc = EXIT_FAILURE;
        }
      }
      else if(strcmp(argv[0],"path") == 0)
      {
        if(argc > 2)
        {
          fprintf(stderr,INVALID_PATH_USE);
          batch_rc = EXIT_FAILURE;
        }
        else if(argc == 1)
        {
          fprintf(stdout, "%s\n", getenv("PATH"));
          fflush(stdout);
          batch_rc = EXIT_SUCCESS;
        }
        else
        {
          setenv("PATH", argv[1], 1);
          batch_rc = EXIT_SUCCESS;
        }
      }
      else if(strcmp(argv[0],"cd") == 0)
      {
        if(argc > 2)
        {
          fprintf(stderr, INVALID_CD_USE);
          batch_rc = EXIT_FAILURE;
        }
        else if(argc == 1)
        {
          if(getenv("HOME") == NULL)
          {
            fprintf(stderr, CD_NO_HOME);
            batch_rc = EXIT_FAILURE;
          }
          else
          {
            int s = chdir(getenv("HOME"));
            if(s == -1)
              batch_rc = EXIT_FAILURE;
            else
             batch_rc = EXIT_SUCCESS;
          }
        }
        else
        {
          if(chdir(argv[1]) == -1)
          {
            perror("cd");
            batch_rc = EXIT_FAILURE;
          }
          else
          {
            batch_rc = EXIT_SUCCESS;
          }
        }
      }
      else if(strcmp(argv[0],"exit") == 0)
      {
        if(argc > 1)
        {
          fprintf(stderr, INVALID_EXIT_USE);
          batch_rc = EXIT_FAILURE;
        }
        else
        {
          //printf("Hello I am exiting\n");
          //fflush(stdout);
          free(cmdline);
          for(int i = 0; i < argc; i++)
          {
            free(argv[i]);
          }
          free(argv);
          fclose(batch_file);
          clean_exit(batch_rc);
          break;
        }
      }
      else
      {
        char* main_cmdline = strdup(cmdline);
        char **main_argv   = malloc(MAX_ARGS * sizeof(char*));
        int main_argc;

        parseline_no_subst(main_cmdline, main_argv, &main_argc);
        //count for number of pipes
        int num_pipes = 0;
        for(int i = 0; i < main_argc; i++)
        {
          if(strcmp(main_argv[i],"|") == 0)
            num_pipes++;
        }

        int num_commands = num_pipes + 1;
        //printf("num_commands = %d\n", num_commands);

        char ** commands = malloc(sizeof(char*)*num_commands);

        //create a copy as strtok is destructive
        char * main_cmdline_copy = strdup(main_cmdline);
        char * copy_ptr = main_cmdline_copy;
        char * command_token; // = strtok(main_cmdline_copy, "|");
        int command_idx = 0;
        int empty_pipe_segment = 0;
        while((command_token = strsep(&copy_ptr,"|")) != NULL)
        {
            //printf("command:%shello", command_token);
            if (strcmp(command_token, " ") == 0 || strcmp(command_token, "\n") == 0) {
              //printf("Empyty command: %s\n", command_token);
              empty_pipe_segment = 1;
              fprintf(stderr, EMPTY_PIPE_SEGMENT);
              batch_rc = EXIT_FAILURE;
              break;
            }
          commands[command_idx++] = strdup(command_token);
          //command_token = strtok(NULL, "|");
        }
        //printf("command_idx = %d\n", command_idx);
        free(main_cmdline_copy);
        free(main_cmdline);
        //printf("empty_pipe_statement:%d \n",empty_pipe_segment);
        if(empty_pipe_segment == 1)
          continue;
        // for(int i = 0; i < num_commands; i++)
        // {
        //   printf("%s\n",commands[i]);
        // }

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
            char * cmdline = strdup(commands[i]);
            char **argv = malloc(MAX_ARGS * sizeof(char*));
            int argc;

            // printf("%s\n",cmdline);
            // fflush(stdout);

            if(i != 0)
            {   
              //make stdin of this process point to prev pipe read end
              dup2(pipefd[i-1][0], STDIN_FILENO);
            }
            if(i != num_commands - 1)
            {
              //make stdout of this process point to next pipe write end
              dup2(pipefd[i][1], STDOUT_FILENO);
            }

            //close all pipes
            //Important as dup2 -> after dup2 both stdin/stdout for that process and pipefd are pointing to same 
            //end. So process will think there are more writers to this end and it will wait indefinitely. 
            for (int j = 0; j < num_pipes; j++) {
              // printf("%s\n 3",cmdline);
              // fflush(stdout);
              close(pipefd[j][0]);
              close(pipefd[j][1]);
            }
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
                else
                {
                  while ((argc > 0) && argv[0] != NULL && (hm_get(alias_hm, argv[0]) != NULL) && (strcmp(hm_get(alias_hm, argv[0]), "") == 0))
                  {
                    for (int i = 0; i < argc - 1; i++)
                      argv[i] = argv[i + 1];
                    argc--;
                  }
                  if (argc > 0)
                    argv[argc] = NULL;
                }

                free(alias_args);
                free(alias_cmd);
              }
            }
            // for(int i = 0; i < argc; i++){
            //   printf("%s ",argv[i]);
            //   fflush(stdout);
            // }
            // printf("\n");
            //check if command is given with a absolute or relative path
            if(argv[0][0] != '.' && argv[0][0] != '/'){
              //check if in path
              // fprintf(stdout, "from the if: %s\n", argv[0]);
              // fflush(stdout);
              char * path = getenv("PATH");
              if(path == NULL || !strcmp(path,""))
              {
                fprintf(stderr, EMPTY_PATH);
                fflush(stderr);
                fclose(batch_file);
                clean_exit(EXIT_FAILURE);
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
                // printf("%s\n",exe_path);
                // fflush(stdout);

                //found an executable in the path
                if(access(exe_path,X_OK) == 0)
                {
                  //fork a process to execute
                  // int fork_rc = fork();

                  // if(fork_rc < 0){
                  //   perror("fork");
                  // }
                  // else if(fork_rc == 0){

                  //   // printf("%s\n",exe_path);
                  //   // fflush(stdout);
                  //   //in child process, execute
                  //   execv(exe_path,argv);

                  //   //ERROR CASE as never returns

                  // }
                  // else
                  // {
                  //   // for (int j = 0; j < num_pipes; j++) {
                  //   //   close(pipefd[j][0]);
                  //   //   close(pipefd[j][1]);
                  //   // }
                  //   wait(NULL);
                  // }

                  execv(exe_path,argv);
                }
                //otherwise seach till end of path
                token = strtok(NULL, ":");
                //printf("%s 2",token);
              }
              if(access(exe_path,X_OK) != 0){
                fprintf(stderr,CMD_NOT_FOUND, argv[0]);
                fclose(batch_file);
                for(int i = 0; i < argc; i++)
                {
                  free(argv[i]);
                }
                free(argv);
                free(cmdline);
                for(int i = 0; i < num_pipes; i++)
                {
                  free(pipefd[i]);
                }
                free(pipefd);
                for(int i = 0;  i < num_commands; i++)
                {
                  free(commands[i]);
                }
                free(commands);
                for(int i = 0; i < main_argc; i++)
                {
                  free(main_argv[i]);
                }
                free(main_argv);
                free(exe_path);
                clean_exit(EXIT_FAILURE);
                //fflush(stderr);
              }
            }
            else
            {
              if(access(argv[0],X_OK) != 0)
              {
                //fprintf(stdout, "%s\n", argv[0]);
                fprintf(stderr,CMD_NOT_FOUND, argv[0]);
                fclose(batch_file);
                for(int i = 0; i < argc; i++)
                {
                  free(argv[i]);
                }
                free(argv);
                free(cmdline);
                for(int i = 0; i < num_pipes; i++)
                {
                  free(pipefd[i]);
                }
                free(pipefd);
                for(int i = 0;  i < num_commands; i++)
                {
                  free(commands[i]);
                }
                free(commands);
                for(int i = 0; i < main_argc; i++)
                {
                  free(main_argv[i]);
                }
                free(main_argv);
                clean_exit(EXIT_FAILURE);
                //fflush(stderr);
              }
              else
              {
                execv(argv[0], argv);
                clean_exit(EXIT_FAILURE);
              }
            }
          }
        }
        for (int j = 0; j < num_pipes; j++) {
          close(pipefd[j][0]);
          close(pipefd[j][1]);
        }
        while(wait(&status) != -1);
        for(int i = 0; i < main_argc; i++)
        {
          free(main_argv[i]);
        }
        free(main_argv);
        for(int i = 0; i < num_commands; i++)
        {
          free(commands[i]);
        }
        free(commands);
        for(int i = 0; i < num_pipes; i++)
        {
          free(pipefd[i]);
        }
        free(pipefd);
        batch_rc = WEXITSTATUS(status);
     }
     da_put(history_arr, cmdline);
     for(int i = 0; i < argc; i++)
     {
      free(argv[i]);
     }
     free(argv);
    }
    free(cmdline);
  }
   fclose(batch_file);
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
