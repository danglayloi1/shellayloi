#include "jobs.h"
#include "executor.h"
#include <iostream>
#include <cerrno>
#include <map>
#include <unistd.h>
#include <sys/wait.h>

std::map<int, Job> jobs;
Job &add_job(Job job) {
    int id = 1;
    while(true) {
        if(jobs.find(id) == jobs.end()) break;
        id++;
    }
    job.id = id;
    jobs[id] = job;
    return jobs[id];
}
void remove_job(int id) {
    jobs.erase(id);
}
int wait_for_job(Job &job) {
    int st = 0;
    while(!job.pids.empty()) {
        pid_t pid = waitpid(-job.pgid, &st, WUNTRACED);
        if(pid < 0) {
            if(errno == EINTR) continue;
            break;
        }
        if(WIFSTOPPED(st)) {
            job.state = JobState::Stopped;
            std::cerr << "\n[" << job.id << "]+  Stopped    " << job.text << "\n";
            return 128 + WSTOPSIG(st);
        }
        std::erase(job.pids, pid);
        if(pid == job.last_pid) job.status = decode_status(st);
    }
    job.state = JobState::Done;
    return job.status;
}
void reap_jobs() {
    for(auto it = jobs.begin(); it != jobs.end(); ) {
        Job &job = it->second;
        while(true) {
            int st;
            pid_t pid = waitpid(-job.pgid, &st, WNOHANG | WUNTRACED);
            if(pid == 0) break;
            if(pid < 0) {
                if(errno == EINTR) continue;
                break;
            }
            if(WIFSTOPPED(st)) {
                if(interactive) std::cerr << "\n[" << job.id << "]+  Stopped    " << job.text << "\n";
                job.state = JobState::Stopped;
                break;
            }
            std::erase(job.pids, pid);
            if(pid == job.last_pid) job.status = decode_status(st);
        }
        if(job.pids.empty()) {
            if(interactive) std::cerr << "[" << job.id << "]+  Done    " << job.text << "\n";
            it = jobs.erase(it);
        }
        else it++;
    }
}