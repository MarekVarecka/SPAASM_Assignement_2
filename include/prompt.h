/*
prompt.h

    Declarations for prompt construction. The prompt format is:
    HH:MM username@hostname#

Platform: Intel x86-64 / Linux
Author:   Marek Varečka
*/

#ifndef PROMPT_H
#define PROMPT_H

// Maximum length of the fully assembled prompt string
#define PROMPT_MAX_LEN 512

/*
prompt_build()
    Assembles the prompt string into out_buf using raw syscall wrappers.
    out_buf must be at least PROMPT_MAX_LEN bytes.
    Format: "HH:MM username@hostname# "
    Returns 0 on success, -1 on any syscall failure.
*/
int prompt_build(char *out_buf);

/*
prompt_show()
    Builds and writes the prompt directly to the given file descriptor
    Typically called with fd = STDOUT_FILENO (1) or a socket fd.
*/
void prompt_show(int fd);

#endif /* PROMPT_H */
