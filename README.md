**This program was developed on WSL environment with Ubuntu, functionality on other operating systems is not guaranteed.**
# File structure

```
shell/
│
├── Makefile                 # Build system for the whole project
│
├── include/
│   ├── shell.h              # Core shell types, constants, shared structs
│   ├── server.h             # Server-side socket management declarations
│   ├── client.h             # Client-side connection declarations
│   ├── commands.h           # Internal command declarations (help, quit, halt, abort)
│   ├── executor.h           # External command execution, pipes, redirections
│   ├── config.h             # Global configuration
│   ├── prompt.h             # Prompt construction declarations
│   └── debug.h              # Declares debug macro used for task 13
│
├── src/
│   ├── main.c               # Entry point, argument parsing (-s/-c/-p/-h/-v/-k)
│   ├── server.c             # Socket setup, accept loop, select(), connection mgmt
│   ├── client.c             # Client mode: connect, relay stdin <-> socket
│   ├── commands.c           # Internal commands
│   ├── executor.c           # fork/exec/pipe/dup/wait
│   ├── prompt.c             # Formats prompt string using asm_syscalls results
│   ├── config.c
│   └── debug.c
│
└── lib/
    ├── strutils.h           # String utility
    └── strutils.c

```

## Configuration
The shell reads configuration from a file provided with `-k` flag.
If there is no `-k` flag triggered the default path it looks for is `pabloshell.conf`.

If there is no configuration file, there is also default configuration hardcoded in source code `config.c` lines `25-33`.

Configuration file has standard key to value mapping, with keys like:
- `timeout` for setting timeout period in seconds for server
- `separator` for setting visual separator for each module, supports powerline characters (starting with `\u`)
- `time`, `user`, `hostname` are switches for displaying that module in prompt
`fg_*` foreground colors
`bg_*` background colors

\* possible colors are: `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white` and their *bright versions*

## Running the shell

First, you have to run the program as a server, with `./main -s` (works also without `-s`). This runs the shell server and also opens client like interface for command execution.

Running the program as a client, the server must be already running, if not the program will exit early. You can run it via `./main -c`.

### Options
- `-s` - run as a server
- `-c` - run as a client
- `-h` - show help message and exits
- `-v` - verbose /debug output to stderr
- `-p <port>` - specify port to listen/connect on

## Internal commands
- `help` - show help message
- `quit` - close this connection
- `halt` -  shut down the entire server
- `abort <n>` - forcefully close connection n

## Special characters
- `#` - comment — rest of line is ignored
- `;` - command separator
- `>` - redirect stdout to file
- `|` - pipe output of one command to next