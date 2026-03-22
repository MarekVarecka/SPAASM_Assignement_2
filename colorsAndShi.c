// #define RESET "\033[0m"

// // Foreground (normal)
// #define FG_BLACK   "\033[30m"
// #define FG_RED     "\033[31m"
// #define FG_GREEN   "\033[32m"
// #define FG_YELLOW  "\033[33m"
// #define FG_BLUE    "\033[34m"
// #define FG_MAGENTA "\033[35m"
// #define FG_CYAN    "\033[36m"
// #define FG_WHITE   "\033[37m"

// // Foreground (bright)
// #define FG_BBLACK   "\033[90m"
// #define FG_BRED     "\033[91m"
// #define FG_BGREEN   "\033[92m"
// #define FG_BYELLOW  "\033[93m"
// #define FG_BBLUE    "\033[94m"
// #define FG_BMAGENTA "\033[95m"
// #define FG_BCYAN    "\033[96m"
// #define FG_BWHITE   "\033[97m"

// // Background (normal)
// #define BG_BLACK   "\033[40m"
// #define BG_RED     "\033[41m"
// #define BG_GREEN   "\033[42m"
// #define BG_YELLOW  "\033[43m"
// #define BG_BLUE    "\033[44m"
// #define BG_MAGENTA "\033[45m"
// #define BG_CYAN    "\033[46m"
// #define BG_WHITE   "\033[47m"

// // Background (bright)
// #define BG_BBLACK   "\033[100m"
// #define BG_BRED     "\033[101m"
// #define BG_BGREEN   "\033[102m"
// #define BG_BYELLOW  "\033[103m"
// #define BG_BBLUE    "\033[104m"
// #define BG_BMAGENTA "\033[105m"
// #define BG_BCYAN    "\033[106m"
// #define BG_BWHITE   "\033[107m"

// #define SEPARATOR   "\ue0b0"

#include <stdio.h>

#define RESET "\033[0m"

// Foreground (normal)
#define FG_BLUE    "\033[34m"
#define FG_WHITE   "\033[37m"

#define FG_BWHITE   "\033[97m"

// Background (normal)
#define BG_BLUE    "\033[44m"

// Background (bright)
#define BG_BWHITE   "\033[107m"

#define SEPARATOR   "\ue0b0"


int main() {
    int abort = 0;
    int buffer_size = 1024;
    char buffer[buffer_size];

    do {
        // Time, blue bg, white text
        printf(BG_BLUE FG_WHITE " 0:08 ");
        // Separator blue -> white
        printf(BG_BWHITE FG_BLUE SEPARATOR " ");
        // user@host, white bg, blue text
        printf("pablo@MarekovDELL " );
        // Separator white -> normal
        printf(RESET FG_BWHITE SEPARATOR " " RESET);

        fgets(buffer, buffer_size, stdin);
        printf("%s", buffer);
        if (*buffer == '\n') abort = 1;
    } while (!abort);
    

    return 0;
}