#include <iostream>
#include <fstream>
#include <cstring>
#include <unistd.h>
using namespace std;

int main(int argc, char **argv)
{
    if(argc != 5)
    {
        cout <<"usage: ./part2_searcher.out <path-to-file> <pattern> <search-start-position> <search-end-position>\nprovided arguments:\n";
        for(int i = 0; i < argc; i++)
            cout << argv[i] << "\n";
        return -1;
    }
    
    char *file_to_search_in = argv[1];
    string pattern = argv[2];
    int search_start_position = atoi(argv[3]);
    int search_end_position = atoi(argv[4]);

    ifstream fin(file_to_search_in, ios::binary);
    if (!fin) {
        cerr << "Error opening file\n";
        return -1;
    }

    int length_to_read = search_end_position - search_start_position + 1;


    length_to_read += pattern.size() - 1;

    fin.seekg(search_start_position);
    string buffer(length_to_read, '\0');
    fin.read(&buffer[0], length_to_read);

    size_t found_pos = buffer.find(pattern);
    if (found_pos != string::npos) {
        long long absolute_pos = search_start_position + found_pos;

    
        if (absolute_pos >= search_start_position && absolute_pos <= search_end_position) {
            cout << "[" << getpid() << "] found at " << absolute_pos << "\n";
            return 1;
        }
    }

    cout << "[" << getpid() << "] didn't find\n";
    return 0;
}