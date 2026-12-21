#include <iostream>
#include <fstream>
#include <cstring>
#include <unistd.h>
#include <signal.h>

using namespace std;

int main(int argc, char **argv)
{
	if(argc != 5)
	{
		cout <<"usage: ./partitioner.out <path-to-file> <pattern> <search-start-position> <search-end-position>\nprovided arguments:\n";
		for(int i = 0; i < argc; i++)
			cout << argv[i] << "\n";
		return -1;
	}
	
	char *file_to_search_in = argv[1];
	char *pattern_to_search_for = argv[2];
	int search_start_position = atoi(argv[3]);
	int search_end_position = atoi(argv[4]);

	//TODO
    // 1. Open file
ifstream fin(file_to_search_in, ios::binary);
if (!fin) {
    cerr << "Error opening file\n";
    return -1;
}

fin.seekg(search_start_position);

int length_to_read = search_end_position - search_start_position + 1;

string buffer(length_to_read, '\0');
fin.read(&buffer[0], length_to_read);

size_t found_pos = buffer.find(pattern_to_search_for);

if (found_pos != string::npos) {
    cout << "[" << getpid() << "] found at " 
         << (search_start_position + found_pos) << "\n";
    return 0;
} else {
    cout << "[" << getpid() << "] didn't find\n";
    return 1;
}
	
}
