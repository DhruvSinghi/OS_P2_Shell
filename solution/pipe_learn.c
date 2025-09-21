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

void wsh_free(void)
{
  // Free any allocated resources here
  //if (alias_hm != NULL) { hm_free(alias_hm); alias_hm = NULL; }
  //if (history_arr != NULL) {da_free(history_arr); history_arr = NULL;}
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


int main()
{
    setenv("PATH", "/bin", 1);
    int num_commands = 3;
    char * commands[] = {"echo hello world", "tr 'a-z' 'A-Z'", "tr ' ' '\n'"};

    int ** pipefd = malloc(sizeof(int*)*num_commands-1);
    for(int i = 0; i < num_commands-1; i++)
    {
        pipefd[i] = malloc(sizeof(int) * 2);
    }

    for(int i = 0; i < num_commands-1; i++)
    {
        if(pipe(pipefd[i]) < 0)
        {
            return -1;
        }
    }

    for(int i = 0; i < num_commands; i++){
        printf("process: %d\n",i);
        int fork_rc = fork();
        if(fork_rc == 0){
            
            // //close unused file descriptors
            // for(int j = 0; j < num_commands; j++)
            // {
            //     if(j != i){
            //         close(pipefd[j][0]);
            //     }
            //     if(j != i+1){
            //         close(pipefd[j][1]);
            //     }
            // }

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
            for (int j = 0; j < num_commands-1; j++) {
                close(pipefd[j][0]);
                close(pipefd[j][1]);
            }
            
            char *cmd_copy = strdup(commands[i]);
            char * cmd = strtok(cmd_copy, " ");
            char * path = malloc(sizeof(char)*(strlen(cmd) + 5 + 1));
            strcpy(path, "/bin/");
            strcat(path, cmd);
            char ** argv = malloc(sizeof(char*)*128);
            int argc;
            parseline_no_subst(commands[i], argv, &argc);
            //printf("%s:%s\n",path, commands[i]);
            execv(path,argv);
        }
    }
    //Follow similar reasoning for parent to close all after forking all children. 
    for (int j = 0; j < num_commands-1; j++) {
        close(pipefd[j][0]);
        close(pipefd[j][1]);
    }
    while (wait(NULL) != -1);

    return 0;
}