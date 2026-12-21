#include <iostream>
#include <fstream>
#include <string>
#include <unistd.h>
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
    if(argc != 5) {
        cout <<"usage: ./part3_searcher.out <path-to-file> <pattern> <search-start-position> <search-end-position>\nprovided arguments:\n";
        for(int i = 0; i < argc; i++)
            cout << argv[i] << "\n";
        return -1;
    }

    ensure_process_group_once();
    signal(SIGTERM, sigterm_handler);

    const char *file_to_search_in     = argv[1];
    string pattern                    = argv[2];
    long long search_start_position   = atoll(argv[3]);
    long long search_end_position     = atoll(argv[4]);

    ifstream fin(file_to_search_in, ios::binary);
    if (!fin) {
        perror("open file");
        return 0; 
    }

    if (search_end_position < search_start_position) {
        cout << "[" << getpid() << "] didn't find\n" << flush;
        return 0;
    }

    long long length_to_read = (search_end_position - search_start_position + 1) 
                               + (pattern.size() - 1);

    fin.seekg(search_start_position);
    string buffer(length_to_read, '\0');
    fin.read(&buffer[0], buffer.size());

    size_t found_pos = buffer.find(pattern);
    if (found_pos != string::npos) {
        long long absolute_pos = search_start_position + found_pos;

        if (absolute_pos >= search_start_position && absolute_pos <= search_end_position) {
            cout << "[" << getpid() << "] found at " << absolute_pos << "\n" << flush;
            return 1;
        }
    }

    cout << "[" << getpid() << "] didn't find\n" << flush;
    return 0;
}
