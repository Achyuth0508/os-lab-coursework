#include <iostream>
#include <fstream>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstdlib>
using namespace std;

int main(int argc, char **argv)
{
    if(argc != 6)
    {
        cout <<"usage: ./part2_partitioner.out <path-to-file> <pattern> <search-start-position> <search-end-position> <max-chunk-size>\nprovided arguments:\n";
        for(int i = 0; i < argc; i++)
            cout << argv[i] << "\n";
        return -1;
    }
    
    char *file_to_search_in = argv[1];
    char *pattern_to_search_for = argv[2];
    int search_start_position = atoi(argv[3]);
    int search_end_position = atoi(argv[4]);
    int max_chunk_size = atoi(argv[5]);

    pid_t my_pid = getpid();
    cout<< "[" << my_pid << "] start position = "
         << search_start_position << " ; end position = " << search_end_position << "\n" << flush;

    long long range_size = search_end_position - search_start_position + 1;
    if (range_size > max_chunk_size)
    {
        long long mid = (search_start_position + search_end_position) / 2;

        pid_t left_child = fork();
        if(left_child < 0){
            perror("Fork failed");
            exit(1);
        }
        if(left_child == 0){
            execl("./part2_partitioner.out", "part2_partitioner.out",
                file_to_search_in, pattern_to_search_for,
                to_string(search_start_position).c_str(),
                to_string(mid).c_str(),
                to_string(max_chunk_size).c_str(), (char *)NULL);
            perror("execl failed");
            exit(1);
        }
        else{
            cout << "[" << my_pid << "] forked left child " << left_child << "\n" << flush;
        }

        pid_t right_child = fork();
        if(right_child < 0){
            perror("Fork failed");
            exit(1);
        }
        if(right_child == 0){
            execl("./part2_partitioner.out", "part2_partitioner.out",
                file_to_search_in, pattern_to_search_for,
                to_string(mid + 1).c_str(),
                to_string(search_end_position).c_str(),
                to_string(max_chunk_size).c_str(), (char *)NULL);
            perror("execl failed");
            exit(1);
        }
        else{
            cout << "[" << my_pid << "] forked right child " << right_child << "\n" << flush;
        }

        bool found = false;
        int status;
        for(int i = 0; i < 2; i++){
            pid_t child_pid = wait(&status);
            if(child_pid == left_child)
                cout << "[" << my_pid << "] left child returned\n" << flush;
            else if(child_pid == right_child)
                cout << "[" << my_pid << "] right child returned\n" << flush;

            if(WIFEXITED(status) && WEXITSTATUS(status) == 1){
                found = true;
            }
        }
        // Same convention as the searcher and the leaf case below: exit 1 = found, 0 = not found.
        // (Returning 0 here inverted the meaning at every other level of the tree.)
        return found ? 1 : 0;
    }
    else
    {
        pid_t searcher_pid = fork();
        if(searcher_pid < 0){
            perror("Fork failed");
            exit(1);
        }
        if(searcher_pid == 0){
            execl("./part2_searcher.out", "part2_searcher.out",
                file_to_search_in, pattern_to_search_for,
                to_string(search_start_position).c_str(),
                to_string(search_end_position).c_str(), (char *)NULL);
            perror("execl failed");
            exit(1);
        }
        else{
            cout << "[" << my_pid << "] forked searcher child "
                 << searcher_pid << "\n" << flush;
        }

        int status;
        waitpid(searcher_pid, &status, 0);
        cout << "[" << my_pid << "] searcher child returned\n" << flush;

        if (WIFEXITED(status) && WEXITSTATUS(status) == 1)
            return 1;
        return 0;
    }
}
