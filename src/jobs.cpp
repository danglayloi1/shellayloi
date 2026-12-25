#include "jobs.h"
#include "executor.h"
#include "shell.h"
#include <cctype>
#include <cerrno>
#include <iostream>
#include <map>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

std::map<int, Job> jobs;
struct termios shell_tmodes;

Job &add_job(Job job) {
    int id = 1;
    while (true) {
        if (jobs.find(id) == jobs.end())
            break;
        id++;
    }
    job.id = id;
    jobs[id] = job;
    return jobs[id];
}
void remove_job(int id) { jobs.erase(id); }
int wait_for_job(Job &job) {
    int st = 0;
    while (!job.pids.empty()) {
        pid_t pid = waitpid(-job.pgid, &st, WUNTRACED);
        if (pid < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (WIFSTOPPED(st)) {
            job.state = JobState::Stopped;
            std::cerr << "\n[" << job.id << "]+  Stopped    " << job.text << "\n";
            return 128 + WSTOPSIG(st);
        }
        std::erase(job.pids, pid);
        if (pid == job.last_pid)
            job.status = decode_status(st);
    }
    job.state = JobState::Done;
    return job.status;
}
void reap_jobs() {
    for (auto it = jobs.begin(); it != jobs.end();) {
        Job &job = it->second;
        while (true) {
            int st;
            pid_t pid = waitpid(-job.pgid, &st, WNOHANG | WUNTRACED);
            if (pid == 0)
                break;
            if (pid < 0) {
                if (errno == EINTR)
                    continue;
                break;
            }
            if (WIFSTOPPED(st)) {
                if (interactive)
                    std::cerr << "\n[" << job.id << "]+  Stopped    " << job.text << "\n";
                job.state = JobState::Stopped;
                break;
            }
            std::erase(job.pids, pid);
            if (pid == job.last_pid)
                job.status = decode_status(st);
        }
        if (job.pids.empty()) {
            if (interactive)
                std::cerr << "[" << job.id << "]+  Done    " << job.text << "\n";
            it = jobs.erase(it);
        } else
            it++;
    }
}
int foreground_job(Job &job, bool cont) {
    if (interactive && job.pgid != 0)
        tcsetpgrp(0, job.pgid);
    if (cont) {
        if (interactive && job.has_tmodes)
            tcsetattr(0, TCSADRAIN, &job.tmodes);
        job.state = JobState::Running;
        kill(-job.pgid, SIGCONT);
    }
    int rc = wait_for_job(job);
    if (interactive) {
        tcsetpgrp(0, shell_pgid);
        if (job.state == JobState::Stopped) {
            tcgetattr(0, &job.tmodes);
            job.has_tmodes = true;
        }
        tcsetattr(0, TCSADRAIN, &shell_tmodes);
        if (rc == 128 + SIGINT)
            std::cout << "\n" << std::flush;
    }
    if (job.state == JobState::Done)
        remove_job(job.id);
    return rc;
}
Job *find_job(const Args &words, const char *cmd) {
    if (jobs.empty()) {
        std::cerr << "shellayloi: " << cmd << ": no current job\n";
        return nullptr;
    }
    if (words.size() == 1) {
        return &jobs.rbegin()->second;
    }
    std::string arg = words[1];
    if (!arg.empty() && arg[0] == '%')
        arg.erase(arg.begin());
    bool not_digit = false;
    for (char c : arg)
        if (!std::isdigit((unsigned char)c))
            not_digit = true;
    if (arg.empty() || arg.size() > 9 || not_digit) {
        std::cerr << "shellayloi: " << cmd << ": " << words[1] << ": no such job\n";
        return nullptr;
    }
    int id = std::stoi(arg);
    if (jobs.find(id) == jobs.end()) {
        std::cerr << "shellayloi: " << cmd << ": " << words[1] << ": no such job\n";
        return nullptr;
    }
    return &jobs[id];
}
bool has_stopped_jobs() {
    for (const auto &[id, j] : jobs) {
        if (j.state == JobState::Stopped)
            return true;
    }
    return false;
}