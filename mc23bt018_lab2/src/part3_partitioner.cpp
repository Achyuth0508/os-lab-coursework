#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstdlib>

using namespace std;

static void sigterm_handler(int) {
    cout << "[" << getpid() << "] received SIGTERM\n" << flush;
    _exit(0);
}

static void ensure_process_group_once() {
    const char* grouped = getenv("PART3_GROUPED");
    if (!grouped) {
        setpgid(0, 0);
        setenv("PART3_GROUPED", "1", 1);
    }
}

int main(int argc, char **argv)
{
    if(argc != 6) {
        cout <<"usage: ./part3_partitioner.out <path-to-file> <pattern> <search-start-position> <search-end-position> <max-chunk-size>\nprovided arguments:\n";
        for(int i = 0; i < argc; i++)
            cout << argv[i] << "\n";
        return -1;
    }

    char *file_to_search_in     = argv[1];
    char *pattern_to_search_for = argv[2];
    long long search_start_position = atoll(argv[3]);
    long long search_end_position   = atoll(argv[4]);
    long long max_chunk_size        = atoll(argv[5]);

    ensure_process_group_once();
    signal(SIGTERM, sigterm_handler);

    pid_t my_pid = getpid();
    cout << "[" << my_pid << "] start position = "
         << search_start_position << " ; end position = "
         << search_end_position << "\n" << flush;

    long long range_size = search_end_position - search_start_position + 1;

    if (range_size > max_chunk_size) {
        long long mid = (search_start_position + search_end_position) / 2;

        pid_t left_child = fork();
        if (left_child == 0) {
            execl("./part3_partitioner.out", "part3_partitioner.out",
                  file_to_search_in, pattern_to_search_for,
                  to_string(search_start_position).c_str(),
                  to_string(mid).c_str(),
                  to_string(max_chunk_size).c_str(), (char*)NULL);
            perror("execl failed");
            exit(1);
        }
        cout << "[" << my_pid << "] forked left child " << left_child << "\n" << flush;

        pid_t right_child = fork();
        if (right_child == 0) {
            execl("./part3_partitioner.out", "part3_partitioner.out",
                  file_to_search_in, pattern_to_search_for,
                  to_string(mid+1).c_str(),
                  to_string(search_end_position).c_str(),
                  to_string(max_chunk_size).c_str(), (char*)NULL);
            perror("execl failed");
            exit(1);
        }
        cout << "[" << my_pid << "] forked right child " << right_child << "\n" << flush;

        bool found = false;
        for (int i = 0; i < 2; i++) {
            int status = 0;
            pid_t child = wait(&status);
            if (child == left_child)
                cout << "[" << my_pid << "] left child returned\n" << flush;
            else if (child == right_child)
                cout << "[" << my_pid << "] right child returned\n" << flush;

            if (WIFEXITED(status) && WEXITSTATUS(status) == 1)
                found = true;
        }

        if (found) {
            kill(-getpgrp(), SIGTERM);
            return 1;
        }
        return 0;
    }
    else {
        pid_t searcher_pid = fork();
        if (searcher_pid == 0) {
            execl("./part3_searcher.out", "part3_searcher.out",
                  file_to_search_in, pattern_to_search_for,
                  to_string(search_start_position).c_str(),
                  to_string(search_end_position).c_str(),
                  (char*)NULL);
            perror("execl failed");
            exit(1);
        }
        cout << "[" << my_pid << "] forked searcher child " << searcher_pid << "\n" << flush;

        int status = 0;
        waitpid(searcher_pid, &status, 0);
        cout << "[" << my_pid << "] searcher child returned\n" << flush;

        if (WIFEXITED(status) && WEXITSTATUS(status) == 1) {
            kill(-getpgrp(), SIGTERM);
            return 1;
        }
        return 0;
    }
}
