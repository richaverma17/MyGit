#ifndef HEADER_H
#define HEADER_H

#include <string>
#include <bits/stdc++.h>
#include <openssl/sha.h>
#include <iomanip>

using namespace std;

// Struct
struct CommitInfo {
    string commitSha;
    string parentSha;
    string message;
    string timestamp;
    string committer;
};

// Function declarations
string calculateSHA1(const string &filepath);
vector<unsigned char> compressData(const string &data);
void writeBlobToGit(const string &data, const string &shaHash);
string decompressData(const char *data, size_t compressedSize);
string getObject(const string &shaHash);
string getObjectType(const string &shahash);
void writeBlobObject(const string &content, const string &sha);
void writeTreeObject(const string &data, const string &sha);
string writeTree(const string &path);
void lstree(const string &treeHash, bool nameOnly);
void addfile(const string &filepath);
string getTimestamp();
void commit(const string &commitMessage);
void logfile();
bool commitExists(const string &commitSha);
bool readCommit(const string &commitSha, string &commitMessage, string &parentSha);
string readObject(const string &commitSha);
string extractTreeSha(const string &commitSha);
vector<string> extractFileSHAs(const string &treeSha);
map<string, string> getFileShaToPathMap();
void checkout(const string &commitSha);

#endif
