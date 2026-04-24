#ifndef AUTH_H
#define AUTH_H

#include <string>

bool registerUser(const std::string& username, const std::string& password);
bool authenticateUser(const std::string& username, const std::string& password);

#endif
