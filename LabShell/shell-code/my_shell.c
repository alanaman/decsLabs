#include <stdio.h>
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

#define MAX_INPUT_SIZE 1024
#define MAX_TOKEN_SIZE 64
#define MAX_NUM_TOKENS 64
#define MAX_BACKGROUND_PROCESSES 64

/* Splits the string by space and returns the array of tokens
 *
 */
char **tokenize(char *line, int* numTokens)
{
	char **tokens = (char **)malloc(MAX_NUM_TOKENS * sizeof(char *));
	char *token = (char *)malloc(MAX_TOKEN_SIZE * sizeof(char));
	int i, tokenIndex = 0, tokenNo = 0;

	for (i = 0; i < strlen(line); i++)
	{

		char readChar = line[i];

		if (readChar == ' ' || readChar == '\n' || readChar == '\t')
		{
			token[tokenIndex] = '\0';
			if (tokenIndex != 0)
			{
				tokens[tokenNo] = (char *)malloc(MAX_TOKEN_SIZE * sizeof(char));
				strcpy(tokens[tokenNo++], token);
				tokenIndex = 0;
			}
		}
		else
		{
			token[tokenIndex++] = readChar;
		}
	}

	free(token);
	tokens[tokenNo] = NULL;
	*numTokens = tokenNo;
	return tokens;
}

void spawn_process(char **tokens, int background) {
	if(background)
	{
		if (execvp(tokens[0], tokens) < 0) {
            printf("Error %d: %s\n", errno, strerror(errno));
            exit(0);
        }
	}
    int pid = fork();
    if (pid == 0) {
        // child process
        if (execvp(tokens[0], tokens) < 0) {
            printf("Error %d: %s\n", errno, strerror(errno));
            exit(0);
        }
    } else {
        int ws = 0;
        while(waitpid(pid, &ws, 0)==-1){}
        if (WEXITSTATUS(ws) != 0) {
            printf("ExitSatus: %d\n", WEXITSTATUS(ws));
        }
    }
}

int shouldExit = 0;

void execute_command(char **tokens, int background)
{
	if(tokens != NULL && tokens[0] != NULL)
	{
		//cd
		if(strcmp(tokens[0], "cd") == 0)
		{
			if(chdir(tokens[1]) != 0)
			{
				printf("cd: Error %d: %s\n", errno, strerror(errno));
			}
		}
		else if(strcmp(tokens[0], "exit") == 0)
		{
			shouldExit = 1;
		}
		else
		{
			spawn_process(tokens, background);
		}
	}
}

void sigintHandler(int sig)
{
	//shell ignores sigint
	//foreground process will get sigint since same pgid
	write(STDOUT_FILENO, "\n", 1);
}



int main(int argc, char *argv[])
{
	char line[MAX_INPUT_SIZE];
	char **tokens;
	int i;
	int backgroundPids[MAX_BACKGROUND_PROCESSES];
	memset(backgroundPids, -1, sizeof(backgroundPids));

    struct sigaction sa = {0};
    sa.sa_handler = sigintHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

	// signal(SIGINT, sigintHandler);

	while (1)
	{
		/* BEGIN: TAKING INPUT */
		bzero(line, sizeof(line));
		char cwd[256];
		getcwd(cwd, sizeof(cwd));
		printf("%s$ ", cwd);
		if(scanf("%[^\n]", line)==EOF)
		{
			continue;
		}
		getchar();

		// printf("Command entered: %s (remove this debug output later)\n", line);
		/* END: TAKING INPUT */


		for(int i = 0; i<MAX_BACKGROUND_PROCESSES; i++)
		{
			if(backgroundPids[i]!=-1)
			{
				if(waitpid(backgroundPids[i], NULL, WNOHANG)>0)
				{
					printf("[%d]\t\tDone\n", backgroundPids[i]);
					backgroundPids[i]=-1;
				}
			}
		}

		line[strlen(line)] = '\n'; // terminate with new line
		int numTokens;
		tokens = tokenize(line, &numTokens);

		//check if supposed to run in background
		int isBackgound = 0;
		if(numTokens > 0 && strcmp(tokens[numTokens-1], "&") == 0)
		{
			numTokens--;
			free(tokens[numTokens]);
			tokens[numTokens]=NULL;
			isBackgound = 1;
		}
		if(isBackgound)
		{
			int pid = fork();
			if(pid==0)
			{
				setpgid(0,0);
				//child executes the command
				execute_command(tokens, isBackgound);
				exit(0);
			}
			else
			{
				printf("[%d]\t\tStarted\n", pid);
				for(int i = 0; i<MAX_BACKGROUND_PROCESSES; i++)
				{
					if(backgroundPids[i]==-1)
					{
						backgroundPids[i]=pid;
						break;
					}
				}
			}
		}
		else
		{
			execute_command(tokens, isBackgound);
		}
		
		// Freeing the allocated memory
		for (i = 0; tokens[i] != NULL; i++)
		{
			free(tokens[i]);
		}
		free(tokens);
		if(shouldExit)
		{
			for(int i = 0; i<MAX_BACKGROUND_PROCESSES; i++)
			{
				if(backgroundPids[i]!=-1)
				{
					printf("killing %d\n", backgroundPids[i]);
					kill(backgroundPids[i], SIGKILL);
				}
			}
			exit(0);
		}
	}
	return 0;
}
