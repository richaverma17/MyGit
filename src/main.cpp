#include "header.h"
#include <iostream>
#include <filesystem>
#include <fstream>

using namespace std;

int main(int argc, char *argv[])
{
    cout << unitbuf;
    cerr << unitbuf;

    if (argc < 2)
    {
        cerr << "No command provided.\n";
        return EXIT_FAILURE;
    }

    string command = argv[1];

    if (command == "init")
    {
        try
        {
            filesystem::create_directory(".git");
            filesystem::create_directory(".git/objects");
            filesystem::create_directory(".git/refs");
            filesystem::create_directory(".git/branches");
            filesystem::create_directory(".git/hooks");
            filesystem::create_directory(".git/info");

            ofstream headFile(".git/HEAD");
            if (headFile.is_open())
            {
                headFile << "ref: refs/heads/main\n";
                headFile.close();
            }
            else
            {
                cerr << "Failed to create .git/HEAD file.\n";
                return EXIT_FAILURE;
            }

            ofstream configFile(".git/config");
            if (configFile.is_open())
            {
                configFile << "[core]\n";
                configFile << "\trepositoryformatversion = 0\n";
                configFile << "\tfilemode = true\n";
                configFile << "\tbare = false\n";
                configFile << "\tlogallrefupdates = true\n";
                configFile.close();
            }
            else
            {
                cerr << "Failed to create .git/config file.\n";
                return EXIT_FAILURE;
            }

            ofstream descriptionFile(".git/description");
            if (descriptionFile.is_open())
            {
                descriptionFile << "Unnamed repository; edit this file to name it for gitweb.\n";
                descriptionFile.close();
            }
            else
            {
                cerr << "Failed to create .git/description file.\n";
                return EXIT_FAILURE;
            }

            cout << "Initialized git directory\n";
            return EXIT_SUCCESS;
        }
        catch (const filesystem::filesystem_error &e)
        {
            cerr << e.what() << '\n';
            return EXIT_FAILURE;
        }
    }
    else if (command == "hash-object")
    {
        string filepath;
        bool writeToGit = (argc > 2 && string(argv[2]) == "-w");
        if (writeToGit)
        {
            filepath = argv[3];
        }
        else
        {
            filepath = argv[2];
        }

        try
        {

            if (filesystem::exists(filepath))
            {
                string fileContent;

                if (filesystem::is_regular_file(filepath))
                {

                    ifstream file(filepath, ios::binary);
                    if (!file)
                    {
                        throw runtime_error("Could not open file: " + filepath);
                    }

                    stringstream buffer;
                    buffer << file.rdbuf();
                    string fileContent = buffer.str();
                    file.close();

                    string header = "blob " + to_string(fileContent.size()) + '\0';
                    string data = header + fileContent;
                    string shaHash = calculateSHA1(data);

                    cout << "SHA1 Hash for file: " << shaHash << endl;
                    if (writeToGit)
                    {
                        writeBlobToGit(data, shaHash);
                    }
                }
                else if (filesystem::is_directory(filepath))
                {

                    ifstream file(filepath, ios::binary);
                    if (!file)
                    {
                        throw runtime_error("Could not open file: " + filepath);
                    }

                    stringstream buffer;
                    buffer << file.rdbuf();
                    string fileContent = buffer.str();
                    file.close();

                    string header = "tree " + to_string(fileContent.size()) + '\0';
                    string data = header + fileContent;
                    string shaHash = calculateSHA1(data);

                    cout << "SHA1 Hash for directory: " << shaHash << endl;
                    if (writeToGit)
                    {
                        writeBlobToGit(data, shaHash);
                    }
                }
                else
                {
                    cout << filepath << " is neither a regular file nor a directory." << endl;
                }
            }
            else
            {
                cerr << "Path does not exist: " << filepath << endl;
            }
        }
        catch (const exception &e)
        {
            cerr << "Error: " << e.what() << endl;
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }
    else if (command == "cat-file")
    {
        if (argc < 4)
        {
            cerr << "Input should be in format: git cat-file <flag> <file_sha> \n";
            return EXIT_FAILURE;
        }
        else if (argc > 4)
        {
            cerr << "Too many arguments provided. Input should be in format: git cat-file <flag> <file_sha> \n";
            return EXIT_FAILURE;
        }

        string shahash = argv[3];

        if (argv[2] == string("-p"))
        {
            string content = getObject(shahash);
            cout << content << "\n";
        }
        else if (argv[2] == string("-t"))
        {
            string objtype = getObjectType(shahash);
            cout << "Object Type: " << objtype << "\n";
        }
        else if (argv[2] == string("-s"))
        {
            string content = getObject(shahash);
            cout << "Size of Object: " << content.size() << "\n";
        }
        else
        {
            cout << "Wrong Flag \n";
        }
    }
    else if (command == "write-tree")
    {
        if (argc > 2)
        {
            cerr << "Too many arguments provided. Input should be in format: git write-file \n";
        }

        string treehash = writeTree(".");
        if (treehash.empty())
        {
            cerr << "Error in writing tree object\n";
            return EXIT_FAILURE;
        }
        cout << treehash << "\n";
    }
    else if (command == "ls-tree")
    {
        string filepath;
        if (argc == 2)
        {
            cout << "usage: ./mygit ls-tree [<options>] <tree-hash> [<path>...]\n\n";

            cout << "\t --name-only \t list only filenames\n";
        }
        else
        {
            bool writeToGit = (argc > 2 && string(argv[2]) == "--name-only");
            if (writeToGit)
            {
                filepath = argv[3];
            }
            else
            {
                filepath = argv[2];
            }
            lstree(filepath, writeToGit);
        }
    }
    else if (command == "add")
    {
        ofstream index(".git/index");
        if (index.is_open())
        {
            index.close();
        }
        else
        {
            cerr << "Failed to create .git/index file.\n";
            return EXIT_FAILURE;
        }
        string filepath;
        if (string(argv[2]) == ".")
        {
            vector<string> files;

            for (const auto &entry : filesystem::directory_iterator("."))
            {
                if (entry.is_regular_file())
                {
                    files.push_back(entry.path().string());
                }
                if (entry.is_directory())
                {
                    files.push_back(entry.path().string());
                }
            }

            for (auto it : files)
            {
                addfile(it);
            }
        }
        else
        {
            for (int i = 2; i < argc; i++)
            {
                filepath = argv[i];
                addfile(filepath);
            }
        }
    }
    else if (command == "commit")
    {
        string msg;
        if (argc == 2)
        {
            msg = "Message not passed \n";
            commit(msg);
        }
        else if (argc == 4 )
        {
            if (argv[2] == string("-m"))
            {
                msg = argv[3];
                commit(msg);
            }
            else
            {
                cout << "Invalid argv[2] \n";
            }
        }
        else
        {
            cout << "Input should be in format: ./mygit commit -m \" Commit message \" ";
        }
    }
    else if (command == "log")
    {
        if (argc < 2 && argc > 2)
        {
            cout << "Input should be in format: ./mygit log";
        }
        logfile();
    }
    else if (command == "checkout")
    {
        if (argc < 3 && argc > 3)
        {
            cout << "Input should be in format: ./mygit checkout <commit_sha>";
        }

        string agr = argv[2];
        checkout(agr);
    }
    else
    {
        cerr << "Unknown command " << command << '\n';
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}