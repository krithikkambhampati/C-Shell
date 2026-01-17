# C-Shell

A fully-featured Unix shell implementation written entirely in C, providing a powerful command-line interface with support for built-in commands, process management, I/O redirection, pipelines, and signal handling.

## Quick Start

### Building and Running

```bash
# Clone or navigate to the project directory
cd C-Shell

# Build the shell
make

# Run the shell
./shell.out
```

The shell will start with an interactive prompt showing your username, hostname, and current directory.

### Basic Usage Examples

```bash
# Navigate directories
<username@hostname:~> hop /tmp
<username@hostname:/tmp> hop -    # Go back to previous directory

# List files
<username@hostname:~> reveal -la

# Run commands in background
<username@hostname:~> sleep 10 &

# Use pipes and redirection
<username@hostname:~> cat file.txt | grep "pattern" > output.txt

# View command history
<username@hostname:~> log

# Exit the shell
<username@hostname:~> exit
```

## Features

### Core Shell Functionality
- **Interactive Command Prompt**: Customizable prompt displaying username, system name, and current directory
- **Command History**: Maintains a log of executed commands with support for command replay
- **POSIX Compliance**: Built following POSIX standards for maximum compatibility

### Built-in Commands

#### `hop` - Directory Navigation
Change directories with support for:
- Absolute and relative paths
- `~` for home directory
- `-` for previous directory
- Multiple directory arguments

```bash
hop /path/to/dir
hop ~
hop -
hop dir1 dir2 dir3
```

#### `reveal` - Enhanced File Listing
List files and directories with detailed information:
- `-a`: Show hidden files
- `-l`: Long format with permissions, size, and timestamps
- Color-coded output (directories in blue, executables in green)

```bash
reveal
reveal -l
reveal -a
reveal -la /path/to/dir
```

#### `log` - Command History Management
View and manage command history:
- `log`: Display last 15 commands
- `log purge`: Clear command history
- `log execute <index>`: Re-execute a command from history

```bash
log
log purge
log execute 5
```

#### `activities` - Process Management
Display all background processes spawned by the shell:
- Shows process ID, command name, and state (Running/Stopped)
- Sorted by command name

```bash
activities
```

#### `ping` - Send Signals to Processes
Send signals to processes by job number:

```bash
ping <job_number> <signal_number>
```

#### `fg` and `bg` - Job Control
- `fg [job_number]`: Bring a background/stopped job to foreground
- `bg [job_number]`: Resume a stopped job in background

```bash
fg 1
bg 2
```

### Advanced Features

#### Process Management
- **Background Processes**: Run commands in background using `&`
  ```bash
  sleep 100 &
  ```
- **Foreground Process Control**: Full support for `Ctrl+C` and `Ctrl+Z` signals
- **Job Tracking**: Automatic tracking of background and stopped processes
- **Process Group Management**: Proper handling of process groups for job control

#### I/O Redirection
- **Input Redirection**: `<` to read from files
- **Output Redirection**: `>` to write to files (overwrite)
- **Append Redirection**: `>>` to append to files
- **Combined Redirection**: Support for both input and output redirection in single command

```bash
command < input.txt > output.txt
command >> log.txt
grep pattern < file.txt
```

#### Pipelines
Chain multiple commands with unlimited pipe length:
```bash
ls -l | grep txt | wc -l
cat file.txt | sort | uniq | head -10
```

#### Command Chaining
Execute multiple commands sequentially using `;`:
```bash
echo "Hello" ; ls -l ; pwd
```

### Signal Handling
- **SIGINT (Ctrl+C)**: Terminates foreground process without exiting shell
- **SIGTSTP (Ctrl+Z)**: Stops foreground process and adds to job list
- **SIGCHLD**: Automatic cleanup of terminated background processes
- **Signal Masking**: Proper signal handling to prevent shell termination

### System Commands
Execute any system command available in `$PATH`:
```bash
gcc program.c -o program
./program
ps aux
top
```

##  Requirements

- **Operating System**: Linux/Unix-based system
- **Compiler**: GCC with C99 support
- **Libraries**: Standard C library (libc)

##  Building the Shell

### Compilation

The project includes a Makefile for easy compilation:

```bash
make
```

This will:
1. Create an `obj/` directory for object files
2. Compile all source files with appropriate flags
3. Generate the `shell.out` executable

### Compilation Flags
- `-std=c99`: C99 standard
- `-D_POSIX_C_SOURCE=200809L`: POSIX 2008 compliance
- `-Wall -Wextra -Werror`: All warnings enabled and treated as errors
- `-fno-asm`: Disable inline assembly

### Clean Build

To remove all build artifacts:

```bash
make clean
```

## 🎮 Usage

### Starting the Shell

```bash
./shell.out
```

### Exiting the Shell

Press `Ctrl+D` or type `exit` to exit the shell gracefully.

### Example Session

```bash
<username@hostname:~>$ hop /tmp
<username@hostname:/tmp>$ reveal -la
<username@hostname:/tmp>$ sleep 100 &
[1] 12345
<username@hostname:/tmp>$ activities
12345 : sleep - Running
<username@hostname:/tmp>$ ping 1 9
Sent signal 9 to process with pid 12345
<username@hostname:/tmp>$ log
1 : hop /tmp
2 : reveal -la
3 : sleep 100 &
<username@hostname:/tmp>$ cat file.txt | grep pattern > output.txt
```

##  Project Structure

```
C-Shell/
├── Makefile              # Build configuration
├── README.md            # Project documentation
├── include/             # Header files
│   ├── activities.h     # Process/job tracking
│   ├── command.h        # Command execution
│   ├── execute.h        # External command execution
│   ├── fg_bg.h          # Foreground/background job control
│   ├── hop.h            # Directory navigation
│   ├── input.h          # Input reading and handling
│   ├── log.h            # Command history
│   ├── parser.h         # Command parsing
│   ├── ping.h           # Signal sending
│   ├── pipeline.h       # Pipeline execution
│   ├── prompt.h         # Shell prompt display
│   ├── reveal.h         # File listing
│   ├── shell.h          # Main shell definitions
│   └── signals.h        # Signal handling
├── src/                 # Source files
│   ├── activities.c     # Process tracking implementation
│   ├── command.c        # Command execution logic
│   ├── execute.c        # External command execution
│   ├── fg_bg.c          # Job control implementation
│   ├── hop.c            # Directory navigation
│   ├── input.c          # Input handling
│   ├── log.c            # Command history management
│   ├── parser.c         # Command parser
│   ├── ping.c           # Signal operations
│   ├── pipeline.c       # Pipeline execution
│   ├── prompt.c         # Prompt generation
│   ├── reveal.c         # File listing implementation
│   ├── shell.c          # Main shell loop
│   └── signals.c        # Signal handlers
└── obj/                 # Object files (generated)
```

##  Implementation Details

### Architecture
- **Modular Design**: Each feature is implemented in separate modules for maintainability
- **Memory Management**: Careful memory allocation and deallocation to prevent leaks
- **Error Handling**: Comprehensive error checking with appropriate error messages

### Key Components

1. **Parser**: Tokenizes and validates input commands, handling quotes, redirections, and pipes
2. **Executor**: Forks processes, sets up redirections, and manages process groups
3. **Signal Manager**: Installs signal handlers and manages foreground/background process signals
4. **Job Controller**: Tracks all processes, maintains job numbers, and handles state transitions
5. **I/O Manager**: Handles file descriptor management for redirections and pipelines

### Process Management
- Each background process is tracked with PID, command name, and state
- Process groups are used for proper job control
- Terminal control is transferred between shell and foreground processes

##  Known Limitations

- Command history is stored in the current directory as `.myshell_history`
- Maximum of 1024 concurrent background processes
- Signal numbers in `ping` are modulo 32

##  Notes

- The shell maintains its home directory as the directory from which it was launched
- Previous directory tracking (`hop -`) is persistent across the session
- Background processes continue running even after the shell exits
- Command history is persistent across shell sessions

##  Development

### Code Style
- Follows C99 standard
- POSIX-compliant system calls
- Consistent error handling patterns
- Clear separation of concerns

### Testing
Test the shell with various scenarios:
- Simple commands and built-ins
- Background and foreground processes
- Complex pipelines
- Signal handling (Ctrl+C, Ctrl+Z)
- I/O redirections
- Edge cases (empty input, invalid commands)

##  License

This project is part of an academic assignment for Operating Systems and Networks coursework.

---

**Built with ❤️ using pure C**
