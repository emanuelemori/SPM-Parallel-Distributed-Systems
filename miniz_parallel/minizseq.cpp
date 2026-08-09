#include <config.hpp>
#include <cmdline.hpp>
#include <utility.hpp>
#include "hpc_helpers.hpp"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        usage(argv[0]);
        return -1;
    }
    // parse command line arguments and set some global variables
    long start=parseCommandLine(argc, argv);
    if (start<0) return -1;


	TIMERSTART(minizseq)
    bool success = true;
	while(argv[start]) {
		size_t filesize=0;
		if (isDirectory(argv[start], filesize)) {
			success &= walkDir(argv[start],COMP);
		} else {
			success &= doWork(argv[start], filesize,COMP);
		}
		start++;
	}
	if (!success) {
		printf("Exiting with (some) Error(s)\n");
		return -1;
	}
	printf("Exiting with Success\n");
	TIMERSTOP(minizseq)
	return 0;
}