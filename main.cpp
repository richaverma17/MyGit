#include <bits/stdc++.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <openssl/sha.h>
#include <cstdio>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <getopt.h>
#include <zlib.h>
#include <ctime>
#include <cstdint>
#include <arpa/inet.h>

using namespace std;

#define BUFFER_SIZE 1024

string calculateSHA1(const string &filepath)
{
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA_CTX sha1;

    SHA1_Init(&sha1);
    SHA1_Update(&sha1, filepath.data(), filepath.size());
    SHA1_Final(hash, &sha1);

    stringstream ss;
    for (int i = 0; i < SHA_DIGEST_LENGTH; i++)
    {
        ss << hex << setw(2) << setfill('0') << (int)hash[i];
    }
    return ss.str();
}

vector<unsigned char> compressData(const string &data)
{
    z_stream deflateStream;
    deflateStream.zalloc = Z_NULL;
    deflateStream.zfree = Z_NULL;
    deflateStream.opaque = Z_NULL;

    deflateStream.next_in = (Bytef *)data.data();
    deflateStream.avail_in = data.size();

    if (deflateInit(&deflateStream, Z_BEST_COMPRESSION) != Z_OK)
    {
        throw runtime_error("Failed to initialize compression stream\n");
    }

    uLongf bufferSize = compressBound(data.size());
    vector<unsigned char> compressedData(bufferSize);

    deflateStream.next_out = compressedData.data();
    deflateStream.avail_out = bufferSize;

    if (deflate(&deflateStream, Z_FINISH) != Z_STREAM_END)
    {
        deflateEnd(&deflateStream);
        throw runtime_error("Compression failed\n");
    }

    compressedData.resize(deflateStream.total_out);
    deflateEnd(&deflateStream);

    return compressedData;
}

void writeBlobToGit(const string &data, const string &shaHash)
{

    vector<unsigned char> compressedData = compressData(data);

    string objectPath = ".git/objects/" + shaHash.substr(0, 2) + "/" + shaHash.substr(2);
    filesystem::create_directories(objectPath.substr(0, objectPath.find_last_of('/'))); // Ensure directory exists

    int outFd = open(objectPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (outFd == -1)
    {
        perror("Failed to open output file \n");
        return;
    }

    if (write(outFd, compressedData.data(), compressedData.size()) == -1)
    {
        perror("Failed to write to output file \n");
        close(outFd);
        return;
    }
    close(outFd);
}

string decompressData(const char *data, size_t compressedSize)
{
    z_stream inflateStream;
    inflateStream.zalloc = Z_NULL;
    inflateStream.zfree = Z_NULL;
    inflateStream.opaque = Z_NULL;

    inflateStream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data));
    inflateStream.avail_in = compressedSize;

    if (inflateInit(&inflateStream) != Z_OK)
    {
        throw runtime_error("Failed to initialize decompression stream\n");
    }

    size_t bufferSize = BUFFER_SIZE;
    string uncompressedData;
    uncompressedData.reserve(bufferSize);

    int ret;
    do
    {
        char buffer[BUFFER_SIZE];
        inflateStream.next_out = reinterpret_cast<Bytef *>(buffer);
        inflateStream.avail_out = sizeof(buffer);

        ret = inflate(&inflateStream, Z_NO_FLUSH);

        if (ret != Z_OK && ret != Z_STREAM_END)
        {
            inflateEnd(&inflateStream);
            throw runtime_error("Failed to decompress data\n");
        }

        uncompressedData.append(buffer, BUFFER_SIZE - inflateStream.avail_out);

    } while (ret != Z_STREAM_END);

    inflateEnd(&inflateStream);

    return uncompressedData;
}

string getObject(const string &shaHash)
{
    string path = ".git/objects/" + shaHash.substr(0, 2) + "/" + shaHash.substr(2);
    int fd = open(path.c_str(), O_RDONLY);
    if (fd == -1)
    {
        return {};
    }

    struct stat sb;
    if (fstat(fd, &sb) == -1)
    {
        close(fd);
        return {};
    }

    vector<char> buffer(sb.st_size);
    ssize_t bytesRead = read(fd, buffer.data(), buffer.size());
    close(fd);

    if (bytesRead <= 0)
    {
        return {};
    }

    string DD = decompressData((buffer.data()), bytesRead);

    size_t nullPos = DD.find('\0');

    if (nullPos != string::npos)
    {

        string sub = DD.substr(nullPos + 1);
        return sub;
    }
    return DD;
}

string getObjectType(const string &shahash)
{
    string path = ".git/objects/" + shahash.substr(0, 2) + "/" + shahash.substr(2);
    struct stat sb;

    ifstream file(path, ios::binary);
    if (!file)
    {
        cerr << "Object file not found: " << path << endl;
        return "";
    }

    ostringstream compressedDataStream;
    compressedDataStream << file.rdbuf();
    string compressedData = compressedDataStream.str();
    file.close();

    try
    {
        string decompressedData = decompressData(compressedData.data(), compressedData.size());

        size_t spacePos = decompressedData.find(' ');
        if (spacePos == string::npos)
        {
            cerr << "Invalid object format." << endl;
            return "";
        }

        return decompressedData.substr(0, spacePos);
    }
    catch (const runtime_error &e)
    {
        cerr << e.what() << endl;
        return "";
    }
}

void writeBlobObject(const string &content, const string &sha)
{
    string objectPath = ".git/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
    filesystem::create_directories(objectPath.substr(0, objectPath.find_last_of('/')));

    ofstream outFile(objectPath, ios::binary);
    if (!outFile)
    {
        cerr << "Error in writing blob object to: " << objectPath << endl;
        return;
    }

    outFile.write(content.c_str(), content.size());
    outFile.close();
}

void writeTreeObject(const string &data, const string &sha)
{
    string objectPath = ".git/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
    filesystem::create_directories(objectPath.substr(0, objectPath.find_last_of('/')));

    ofstream outFile(objectPath, ios::binary);
    if (!outFile)
    {
        cerr << "Failed to create tree object file.\n";
        return;
    }

    outFile.write(data.c_str(), data.size());
    outFile.close();
}

string writeTree(const string &path)
{
    ostringstream treeData;
    string addLogPath = ".git/add.log";

    if (!filesystem::exists(addLogPath))
    {
        string emptyTreeContent;
        string emptyTreeHeader = "tree 0\0";
        string emptyTreeSha = calculateSHA1(emptyTreeHeader + emptyTreeContent);
        writeTreeObject(emptyTreeContent, emptyTreeSha);
        cout << "SHA for empty tree: " << emptyTreeSha << "\n";
        return emptyTreeSha;
    }

    ifstream addLogFile(addLogPath);
    vector<string> shaHashes;

    if (!addLogFile)
    {
        cerr << "Error opening " << addLogPath << endl;
        return "";
    }

    string line;
    while (getline(addLogFile, line))
    {
        stringstream ss(line);
        string relativePath, shaHash, mode;

        ss >> relativePath >> shaHash >> mode;
        if (addLogFile.good() && shaHash.length() == 40)
        {
            treeData << mode << " " << shaHash << '\0' << relativePath << '\t';
        }
    }
    addLogFile.close();

    string treeContent = treeData.str();
    string treeHeader = "tree " + to_string(treeContent.size()) + '\0';
    string treeSha = calculateSHA1(treeHeader + treeContent);
    writeTreeObject(treeContent, treeSha);
    // cout << "SHA for created tree: " << treeSha << "\n";

    return treeSha;
}

string readTreeObject(const string &sha)
{
    string objectPath = ".git/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
    ifstream inFile(objectPath, ios::binary);

    if (!inFile)
    {
        cerr << "Failed to open tree object file: " << objectPath << endl;
        return "";
    }

    ostringstream buffer;
    buffer << inFile.rdbuf();
    return buffer.str();
}

void lstree(const string &treeHash, bool nameOnly)
{
    string treeData = readTreeObject(treeHash);

    if (treeData.empty())
    {
        cerr << "No tree data found for SHA: " << treeHash << endl;
        return;
    }

    size_t pos = 0;
    while (pos < treeData.size())
    {
        size_t spacePos = treeData.find(' ', pos);
        if (spacePos == string::npos)
            break;

        string type = treeData.substr(pos, spacePos - pos);
        pos = spacePos + 1;

        size_t nullPos = treeData.find('\0', pos);
        if (nullPos == string::npos)
            break;

        string shaBinary = treeData.substr(pos, 40);
        pos = nullPos + 1;

        size_t tabPos = treeData.find('\t', pos);
        string name;
        if (tabPos != string::npos)
        {
            name = treeData.substr(pos, tabPos - pos);
            pos = tabPos + 1;
        }
        else
        {
            name = treeData.substr(pos);
            pos = treeData.size();
        }

        string mode;
        if (type == "tree")
        {
            mode = "040000";
        }
        else if (type == "blob")
        {
            mode = "100644";
        }
        else
        {
            type = "unknown";
        }

        if (nameOnly)
        {
            cout << name << endl;
        }
        else
        {
            cout << mode << " " << type << " " << shaBinary << " " << name << endl;
        }
    }
}

bool isempty(ifstream &file)
{
    return file.peek() == ifstream::traits_type::eof();
}

void addfile(const string &filepath)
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

    string blobDir = ".git/objects/" + shaHash.substr(0, 2);
    filesystem::create_directories(blobDir);
    string Path = blobDir + "/" + shaHash.substr(2);

    if (!filesystem::exists(Path))
    {
        ifstream srcFile(filepath, ios::binary);
        ofstream destFile(Path, ios::binary);
        destFile.write(fileContent.data(), fileContent.size());
    }

    filesystem::path relativePath = filesystem::relative(filepath, filesystem::current_path());
    auto lastWriteTime = filesystem::last_write_time(filepath);
    auto filePerms = filesystem::status(filepath).permissions();

    ofstream indexFile(".git/index", ios::app | ios::binary);
    ofstream addLogFile(".git/add.log", ios::app);
    if (!indexFile)
    {
        cout << "Error opening .git/index" << endl;
        return;
    }
    if (!addLogFile)
    {
        cout << "Error opening .git/add.log" << endl;
        return;
    }

    string mode;
    if (filesystem::is_regular_file(filepath))
    {
        mode = "blob";
    }
    else if (filesystem::is_directory(filepath))
    {
        mode = "tree";
    }

    indexFile.write(shaHash.c_str(), shaHash.size());
    indexFile.put('\t');
    string relativePaths = relativePath.string();
    indexFile.write(relativePaths.data(), relativePaths.size());
    indexFile.put('\0');
    indexFile.put('\t');

    indexFile.write(reinterpret_cast<const char *>(&lastWriteTime), sizeof(lastWriteTime));
    indexFile.put('\t');
    indexFile.write(reinterpret_cast<const char *>(&filePerms), sizeof(filePerms));

    addLogFile << relativePaths << " " << shaHash << " " << mode << endl;
    cout << "Staged file " << filepath << " with SHA-1: " << shaHash << endl;
}

string getTimestamp()
{
    time_t now = time(nullptr);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return buf;
}

string generateTreeObject()
{
    ifstream indexFile(".git/index", ios::binary);
    if (!indexFile)
    {
        cerr << "Index file not found.\n";
        return "";
    }

    ostringstream treeData;
    string filePath, sha;
    int filePermissions;

    while (indexFile >> filePermissions >> sha >> filePath)
    {
        treeData << filePermissions << " " << filePath << "\0" << sha;
    }

    string treeSha = calculateSHA1(treeData.str());
    string treePath = ".git/objects/" + treeSha.substr(0, 2) + "/" + treeSha.substr(2);
    filesystem::create_directories(treePath.substr(0, treePath.find_last_of('/')));
    ofstream treeFile(treePath, ios::binary);
    treeFile << treeData.str();
    treeFile.close();

    return treeSha;
}

void writeCommitObject(const string &commitData, const string &commitSha)
{
    string commitPath = ".git/objects/" + commitSha.substr(0, 2) + "/" + commitSha.substr(2);
    filesystem::create_directories(commitPath.substr(0, commitPath.find_last_of('/')));
    ofstream commitFile(commitPath, ios::binary);
    commitFile << commitData;
    commitFile.close();
}

void updateHead(const string &commitSha)
{
    ofstream headFile(".git/HEAD", ios::trunc);
    headFile << commitSha;
}

void commit(const string &commitMessage)
{
    string timestamp = getTimestamp();
    string parentSha;

    ifstream headFile(".git/HEAD");
    if (headFile)
    {
        getline(headFile, parentSha);
    }

    string treeSha = generateTreeObject();
    if (treeSha.empty())
    {
        cerr << "Error generating tree object.\n";
        return;
    }

    ostringstream commitData;
    commitData << "tree " << treeSha << "\n";
    if (!parentSha.empty())
    {
        commitData << "parent " << parentSha << "\n";
    }
    commitData << "author " << "Richa Verma <richa17@example.com> " << timestamp << "\n";
    commitData << "committer " << "Richa Verma <richa17@example.com> " << timestamp << "\n";
    commitData << "\n"   << commitMessage << "\n";

    string commitSha = calculateSHA1(commitData.str());
    writeCommitObject(commitData.str(), commitSha);

    updateHead(commitSha);

    ofstream commitLogFile(".git/commits.log", ios::app);
    if (commitLogFile.is_open())
    {
        commitLogFile << "Commit SHA: " << commitSha << "\n";
        if (!parentSha.empty())
            commitLogFile << "Parent SHA: " << parentSha << "\n";
        commitLogFile << "Message: " << commitMessage << "\n";
        commitLogFile << "Timestamp: " << timestamp << "\n";
        commitLogFile << "Committer: " << "Richa Verma <richa17@gmail.com>\n";
        commitLogFile << "---------------------------\n";
        commitLogFile.close();
    }
    else
    {
        cerr << "Error: Unable to write to commits log.\n";
    }

    cout << "Commit SHA: " << commitSha << endl;
}

struct CommitInfo
{
    string commitSha;
    string parentSha;
    string message;
    string timestamp;
    string committer;
};

bool startsWith(const string &str, const string &prefix)
{
    return str.rfind(prefix, 0) == 0;
}

void logfile()
{
    vector<CommitInfo> commits;

    ifstream commitLogFile(".git/commits.log");
    if (!commitLogFile.is_open())
    {
        cerr << "Error: Unable to open commit history log.\n";
        return;
    }

    string line;
    CommitInfo commit;
    while (getline(commitLogFile, line))
    {
        if (startsWith(line, "Commit SHA:"))
        {
            if (!commit.commitSha.empty())
            {
                commits.push_back(commit);
                commit = CommitInfo();
            }
            commit.commitSha = line.substr(line.find(":") + 2);
        }
        else if (startsWith(line, "Parent SHA:"))
        {
            commit.parentSha = line.substr(line.find(":") + 2);
        }
        else if (startsWith(line, "Message:"))
        {
            commit.message = line.substr(line.find(":") + 2);
        }
        else if (startsWith(line, "Timestamp:"))
        {
            commit.timestamp = line.substr(line.find(":") + 2);
        }
        else if (startsWith(line, "Committer:"))
        {
            commit.committer = line.substr(line.find(":") + 2);
        }
    }
    if (!commit.commitSha.empty())
        commits.push_back(commit);

    for (auto it = commits.rbegin(); it != commits.rend(); ++it)
    {
        cout << "Commit SHA: " << it->commitSha << "\n";
        if (!it->parentSha.empty())
            cout << "Parent SHA: " << it->parentSha << "\n";
        cout << "Message: " << it->message << "\n";
        cout << "Timestamp: " << it->timestamp << "\n";
        cout << "Committer: " << it->committer << "\n";
        cout << "---------------------------\n";
    }
}

string trim(const string &str)
{
    size_t first = str.find_first_not_of(' ');
    size_t last = str.find_last_not_of(' ');
    return (first == string::npos) ? "" : str.substr(first, (last - first + 1));
}

bool commitExists(const string &commitSha)
{
    ifstream commitLog(".git/commits.log");
    if (!commitLog.is_open())
    {
        cerr << "Could not open the commits log file." << endl;
        return false;
    }

    string line;
    while (getline(commitLog, line))
    {
        if (line.find("Commit SHA: ") == 0)
        {
            string foundSha = line.substr(12);

            foundSha = trim(foundSha);

            if (foundSha == commitSha)
            {
                return true;
            }
        }
    }

    return false;
}

bool readCommit(const string &commitSha, string &commitMessage, string &parentSha)
{
    ifstream commitLog(".git/commits.log");
    if (!commitLog.is_open())
    {
        cerr << "Could not open the commits log file." << endl;
        return false;
    }

    string line;
    bool found = false;
    while (getline(commitLog, line))
    {
        if (line.find("Commit SHA: " + commitSha) == 0)
        {
            found = true;
            while (getline(commitLog, line) && found)
            {
                if (line.find("Parent SHA: ") == 0)
                {
                    parentSha = line.substr(13);
                }
                else if (line.find("Message: ") == 0)
                {
                    commitMessage = line.substr(9);
                }
                else if (line.empty())
                {
                    break;
                }
            }
            break;
        }
    }

    return found;
}

string readObject(const string &commitSha)
{

    string objectDir = ".git/objects/" + commitSha.substr(0, 2);
    string objectFile = commitSha.substr(2);

    string objectPath = objectDir + "/" + objectFile;

    if (!filesystem::exists(objectDir))
    {
        cerr << "Directory does not exist: " << objectDir << endl;
        throw runtime_error("Object directory not found.");
    }
    if (!filesystem::exists(objectPath))
    {
        cerr << "File does not exist: " << objectPath << endl;
        throw runtime_error("Object file not found.");
    }

    ifstream file(objectPath, ios::binary);
    if (!file)
    {
        throw runtime_error("Could not open file: " + objectPath);
    }

    vector<char> fileData((std::istreambuf_iterator<char>(file)),istreambuf_iterator<char>());
    file.close();

    string fileContent(fileData.begin(), fileData.end());

    return fileContent;
}

string extractTreeSha(const string &commitSha)
{
    string objectPath = ".git/objects/" + commitSha.substr(0, 2) + "/" + commitSha.substr(2);
    ifstream file(objectPath);
    if (!file)
    {
        throw runtime_error("Could not open file: " + objectPath);
    }

    stringstream buffer;
    buffer << file.rdbuf();
    string commitData = buffer.str();

    stringstream stream(commitData);
    string line, treeSha;

    while (getline(stream, line))
    {
        if (line.find("tree ") == 0)
        {
            treeSha = line.substr(5);
            break;
        }
    }

    return treeSha;
}

vector<string> extractFileSHAs(const string &treeSha)
{
    string treeData = extractTreeSha(treeSha);
    vector<string> fileSHAs;

    ifstream addLogFile(".git/add.log");

    if (!addLogFile.is_open())
    {
        cerr << "Error opening log file: .git/add.log" << endl;
        return fileSHAs;
    }

    string line;
    while (getline(addLogFile, line))
    {
        istringstream lineStream(line);
        string relativePath, shaHash, mode;

        lineStream >> relativePath >> shaHash >> mode;

        if (!shaHash.empty())
        {
            fileSHAs.push_back(shaHash); 
        }
    }

    addLogFile.close();

    return fileSHAs;
}

void writeFileContent(const string &filePath, const string &content)
{
    ofstream outFile(filePath);
    if (outFile)
    {
        outFile << content;
        outFile.close();
    }
    else
    {
        cerr << "Error opening file: " << filePath << endl;
    }
}

map<string, string> getFileShaToPathMap()
{
    map<string, string> shaToPathMap;
    ifstream addLogFile(".git/add.log");

    if (!addLogFile.is_open())
    {
        cerr << "Error opening log file: .git/add.log" << endl;
        return shaToPathMap;
    }

    string line;
    while (getline(addLogFile, line))
    {
        istringstream lineStream(line);
        string relativePath, shaHash, mode;

        lineStream >> relativePath >> shaHash >> mode;

        if (!shaHash.empty())
        {
            shaToPathMap[shaHash] = relativePath;
        }
    }

    addLogFile.close();
    return shaToPathMap;
}

void checkout(const string &commitSha)
{
    string treeSha = extractTreeSha(commitSha);

    vector<string> fileSHAs = extractFileSHAs(treeSha);

    map<string, string> shaToPathMap = getFileShaToPathMap();

    for (const auto &fileSha : fileSHAs)
    {
        if (shaToPathMap.find(fileSha) != shaToPathMap.end())
        {
            string filePath = shaToPathMap[fileSha];
            string fileContent = readObject(fileSha);

            writeFileContent(filePath, fileContent);
        }
        else
        {
            cerr << "Warning: SHA " << fileSha << " not found in .git/add.log" << endl;
        }
    }

    cout << "Checkout to commit " << commitSha << " completed." << endl;
}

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
