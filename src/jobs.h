#pragma once
#include "shell.h"
#include <map>
#include <string>
#include <sys/types.h>
#include <termios.h>
#include <vector>

enum class JobState { Running, Stopped, Done };
struct Job {
    int id;
    pid_t pgid;
    std::vector<pid_t> pids;
    pid_t last_pid;
    int status = 0;
    JobState state = JobState::Running;
    std::string text;
    struct termios tmodes{};
    bool has_tmodes = false;
};

extern std::map<int, Job> jobs;
extern struct termios shell_tmodes;

Job &add_job(Job job);
void remove_job(int id);
int wait_for_job(Job &job);
void reap_jobs();
int foreground_job(Job &job, bool cont);
Job *find_job(const Args &words, const char *cmd);
bool has_stopped_jobs();