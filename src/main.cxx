#include "commands.hxx"

int main(int argc, char *argv[])
{
    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cerr << "Logs from your program will appear here!\n";

    // Uncomment this block to pass the first stage

    if (argc < 2) {
        std::cerr << "No command provided.\n";
        return EXIT_FAILURE;
    }

    std::string command = argv[1];

    if (command == "init") {
        bool success = git_init();
        if(!success) return EXIT_FAILURE;
    }
    else if(command == "cat-file")
    {
        bool success = cat_file(argc, argv);
        if(!success) return EXIT_FAILURE;
    }
    else if(command == "hash-object"){
        bool success = hash_object(argc, argv);
        if(!success) return EXIT_FAILURE;
    }
    else if(command == "ls-tree")
    {
        bool success = ls_tree(argc, argv);
        if(!success) return EXIT_FAILURE;
    }
    else {
        std::cerr << "Unknown command " << command << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
