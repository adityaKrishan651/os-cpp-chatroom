#include "commands.h"
#include "auth.h"
#include <sstream>

bool handleCommand(const std::string& msg, std::shared_ptr<ClientInfo> client, std::vector<std::string>& usersList, std::string& response) {
    std::istringstream iss(msg);
    std::string cmd;
    iss >> cmd;

    if (cmd == "/register") {
        std::string user, pass;
        if (iss >> user >> pass) {
            if (registerUser(user, pass)) {
                response = "Registration successful! You can now /login.\n";
            } else {
                response = "Error: Username already exists.\n";
            }
        } else {
            response = "Usage: /register <username> <password>\n";
        }
        return true;
    }
    
    if (cmd == "/login") {
        std::string user, pass;
        if (iss >> user >> pass) {
            if (authenticateUser(user, pass)) {
                client->name = user;
                client->authState = AuthState::AUTHENTICATED;
                response = "Login successful! Welcome to the chat, " + user + ".\n";
            } else {
                response = "Error: Invalid username or password.\n";
            }
        } else {
            response = "Usage: /login <username> <password>\n";
        }
        return true;
    }

    if (cmd == "/users") {
        response = "Online users:\n";
        for (auto& name : usersList) {
            response += name + "\n";
        }
        return true;
    }
    
    return false; // Not a command we handle here
}
