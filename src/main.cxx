#include "commands.hxx"
#include <iostream>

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
        if(std::string(argv[2]) != "-p")
        {
            return EXIT_FAILURE;
        }

        std::vector<byte> content;
        bool success = cat_file(argv[argc-1], content);
        if(!success) return EXIT_FAILURE;
        std::cout << content.data();
    }
    else if(command == "hash-object"){

        if(std::string(argv[2]) != "-w")
        {
            return EXIT_FAILURE;
        }

        std::string hash;
        bool success = hash_object(argv[argc-1], hash);
        if(!success) return EXIT_FAILURE;
        std::cout << hash << std::endl;
    }
    else if(command == "ls-tree")
    {
        if(argc < 3)
        {
            std::cerr << "Incomplete command" << std::endl;
            return EXIT_FAILURE;
        }

        std::vector<TreeEntry> entries;
        bool success = ls_tree(argv[argc-1], entries);
        if(!success) return EXIT_FAILURE;
        if(std::string(argv[2]) == "--name-only")
        {
            for(const auto& entry: entries)
            {
                std::cout << entry.name << std::endl;
            }
        }
    }
    else if(command == "write-tree")
    {
        std::string hash;
        bool success = write_tree(hash);
        if(!success) return EXIT_FAILURE;

        std::cout << hash << std::endl;
    }
    else if(command == "commit-tree")
    {
        if(argc < 7)
        {
            std::cerr << "Incomplete command" << std::endl;
            return EXIT_FAILURE;
        }

        if(std::string(argv[3]) != "-p" && std::string(argv[5]) != "-m")
        {
            return EXIT_FAILURE;
        }

        std::string hash;
        bool success = commit_tree(argv[2], argv[4], argv[6], hash);
        if(!success) return EXIT_FAILURE;

        std::cout << hash << std::endl;
    }
    else if(command == "clone")
    {
        bool success = clone_url(argv[2], argv[argc-1]);
        if(!success) return EXIT_FAILURE;
    }
    else {
        std::cerr << "Unknown command " << command << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
