================================================================
                       myShell - README
================================================================

Project Description
-------------------
myShell is a fully functional Unix-like command-line shell created in a single C++ source file.
It demonstrates core operating systems concepts including:

- Process creation and management (fork, execvp, waitpid)
- Inter-process communication through pipes
- I/O redirection (<, >, >>)
- Background execution (&)
- Built-in commands that modify shell state (cd, exit)
- Parsing of pipelines, redirections, and arguments

The shell behaves like a simplified version of bash/zsh and handles command lines such as:

    cat file.txt | grep "error" > output.log &

Compilation Instructions
------------------------
Requirements: g++ with C++17 support (which is standard on macOS/Linux)

To compile:
    can press the play button, open terminal

To run:
    ./myShell

(You will see a prompt showing your current directory followed by " $ ")

Usage Examples
--------------
Basic commands:
    ls -la
    pwd
    echo Hello World

Built-in commands:
    cd /tmp
    cd               
    pwd
    echo
    exit       

I/O Redirection:
    echo "test data" > test.txt
    echo "second line" >> test.txt
    cat < test.txt
    cat < test.txt > copy.txt

Pipelines:
    ls -la | grep cpp
    ps aux | grep bash | wc -l
    cat file.txt | sort | uniq > cleaned.txt

Background execution:
    sleep 5 &

Combined example:
    cat < large.log | grep ERROR | wc -l > error_count.txt &

Error handling (which all produce proper messages):
    nonexistent_command
    cat < missing.txt
    cd /nonexistent/directory

Known Limitations
-----------------
- Built-in commands (cd, pwd, echo, exit) are not supported inside pipelines
  (e.g., "cd /tmp | pwd" will not change directory)
- No support for quoting ("...", '...') or variable expansion ($VAR)
- No job control
- No command history or arrow-key navigation
- No support for command substitution $(...), ;, &&, ||, or () grouping

Author: Christopher Gruytch / Micah Misumi
Date:   December 1 2025
Course: Operating Systems


Thank you for using myShell!