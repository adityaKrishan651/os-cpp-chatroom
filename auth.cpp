#include "auth.h"
#include <fstream>
#include <sstream>
#include <iostream>

std::string simpleHash(const std::string& s) {
    unsigned long hash = 5381;
    for (char c : s) {
        hash = ((hash << 5) + hash) + c; /* hash * 33 + c */
    }
    return std::to_string(hash);
}

bool registerUser(const std::string& username, const std::string& password) {
    std::ifstream inFile("users.txt");
    std::string line;
    while (std::getline(inFile, line)) {
        std::istringstream iss(line);
        std::string u, p;
        if (iss >> u >> p) {
            if (u == username) return false; // already exists
        }
    }
    inFile.close();

    std::ofstream outFile("users.txt", std::ios::app);
    outFile << username << " " << simpleHash(password) << "\n";
    return true;
}

bool authenticateUser(const std::string& username, const std::string& password) {
    std::ifstream inFile("users.txt");
    std::string line;
    std::string targetHash = simpleHash(password);
    
    while (std::getline(inFile, line)) {
        std::istringstream iss(line);
        std::string u, p;
        if (iss >> u >> p) {
            if (u == username && p == targetHash) return true;
        }
    }
    return false;
}
