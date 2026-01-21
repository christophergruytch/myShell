#include <iostream>
#include <vector>
#include <string>
#include <sstream>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <cstdlib>

struct Command
{
    std::vector<std::string> args;
    std::string input_file;
    std::string output_file;
    bool append = false;
    bool background = false;
};

// shows current directory (like terminal for bash/zsh)
std::string prompt()
{
    char cwd[1024];
    return (getcwd(cwd, sizeof(cwd)) ? std::string(cwd) + " $ " : "myShell> ");
}

// Split by delimiter (used for '|'), used to prepare to create pipelines (prepares the data)
std::vector<std::string> split(const std::string &s, char delim)
{
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, delim))
        if (!part.empty())
            out.push_back(part);
    return out;
}
// we call split(line, '|') on  ls -la | grep cpp | wc -l
// the result of this? we get something like out = {"ls -la ", " grep cpp", " wc -l"}

// Parse one full line into commands and redirections
std::vector<Command> parse(const std::string &raw)
{
    std::string line = raw;
    bool bg = false;
    while (!line.empty() && (line.back() == ' ' || line.back() == '&'))
    {
        if (line.back() == '&')
            bg = true;
        line.pop_back();
    }

    std::vector<Command> cmds;
    for (auto &seg : split(line, '|'))
    {
        Command c;
        std::istringstream iss(seg);
        std::string token;

        while (iss >> token)
        {
            if (token == "<")
                iss >> c.input_file;
            else if (token == ">")
            {
                iss >> c.output_file;
                c.append = false;
            }
            else if (token == ">>")
            {
                iss >> c.output_file;
                c.append = true;
            }
            else
                c.args.push_back(token);
        }
        c.background = bg;
        if (!c.args.empty())
            cmds.push_back(c);
    }
    return cmds;
}

// Run built-in commands (cd, pwd, exit)
bool run_builtin(const Command &c)
{
    if (c.args.empty())
        return true;

    const std::string &cmd = c.args[0];

    if (cmd == "exit")
    {
        exit(0); // exit must stay in parent
    }

    if (cmd == "cd")
    {
        const char *dir = c.args.size() > 1 ? c.args[1].c_str() : getenv("HOME");
        if (chdir(dir) != 0)
            perror("cd");
        return true;
    }

    if (cmd == "pwd")
    {
        char path[1024];
        if (getcwd(path, sizeof(path)))
            std::cout << path << '\n';
        return true;
    }

    return false;
}

// Execute one command (with possible redirections)
void exec_command(const Command &c)
{
    if (run_builtin(c))
        return;

    pid_t pid = fork();
    if (pid == 0) // child
    {
        // Handle redirections FIRST
        if (!c.input_file.empty())
        {
            int fd = open(c.input_file.c_str(), O_RDONLY);
            if (fd < 0)
            {
                perror("open input");
                exit(1);
            }
            dup2(fd, 0);
            close(fd);
        }
        if (!c.output_file.empty())
        {
            int flags = O_WRONLY | O_CREAT;
            if (c.append)
                flags |= O_APPEND;
            else
                flags |= O_TRUNC;
            int fd = open(c.output_file.c_str(), flags, 0644);
            if (fd < 0)
            {
                perror("open output");
                exit(1);
            }
            dup2(fd, 1);
            close(fd);
        }

        // Now run built-ins in child too!
        if (run_builtin(c))
        {
            exit(0); // built-in succeeded
        }

        // Otherwise exec external
        std::vector<char *> argv;
        for (const auto &a : c.args)
            argv.push_back(const_cast<char *>(a.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        perror("execvp");
        exit(1);
    }
    else if (pid > 0)
    {
        if (!c.background)
            waitpid(pid, nullptr, 0);
    }
    else
        perror("fork");
}

// Execute full pipeline
void execute(const std::vector<Command> &cmds)
{
    if (cmds.empty())
        return;
    if (cmds.size() == 1)
    {
        exec_command(cmds[0]);
        return;
    }

    // Multiple commands -> pipeline
    int n = cmds.size();
    int pipefds[2 * (n - 1)];
    for (int i = 0; i < n - 1; ++i)
        pipe(pipefds + i * 2);

    for (int i = 0; i < n; ++i)
    {
        if (run_builtin(cmds[i]))
            continue; // built-ins not in pipeline

        pid_t pid = fork();
        if (pid == 0)
        {
            // Connect pipes
            if (i > 0)
            {
                dup2(pipefds[(i - 1) * 2], 0);
            }
            if (i < n - 1)
            {
                dup2(pipefds[i * 2 + 1], 1);
            }

            // Close all pipe fds in child
            for (int j = 0; j < 2 * (n - 1); ++j)
                close(pipefds[j]);

            // File redirections (same as single command)
            if (!cmds[i].input_file.empty())
            {
                int fd = open(cmds[i].input_file.c_str(), O_RDONLY);
                if (fd >= 0)
                {
                    dup2(fd, 0);
                    close(fd);
                }
            }
            if (!cmds[i].output_file.empty())
            {
                int flags = O_WRONLY | O_CREAT | (cmds[i].append ? O_APPEND : O_TRUNC);
                int fd = open(cmds[i].output_file.c_str(), flags, 0644);
                if (fd >= 0)
                {
                    dup2(fd, 1);
                    close(fd);
                }
            }

            std::vector<char *> argv;
            for (const auto &a : cmds[i].args)
                argv.push_back(const_cast<char *>(a.c_str()));
            argv.push_back(nullptr);
            execvp(argv[0], argv.data());
            perror("execvp");
            exit(1);
        }
    }

    // Parent: close all pipe file descriptors (pipefds)
    for (int i = 0; i < 2 * (n - 1); ++i)
        close(pipefds[i]);

    // Wait for all children unless background
    if (!cmds[0].background)
    {
        for (int i = 0; i < n; ++i)
        {
            int status;
            wait(nullptr);
        }
    }
}

int main()
{
    std::string line;
    while (true)
    {
        std::cout << prompt();
        std::cout.flush();

        if (!std::getline(std::cin, line))
        {
            std::cout << "\nexit\n";
            break;
        }
        if (line.empty())
            continue;

        auto commands = parse(line);
        execute(commands);
    }
    return 0;
}