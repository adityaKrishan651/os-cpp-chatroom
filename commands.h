#ifndef COMMANDS_H
#define COMMANDS_H

#include <string>
#include <vector>
#include <memory>
#include "server_types.h"

bool handleCommand(const std::string& msg, std::shared_ptr<ClientInfo> client, std::vector<std::string>& usersList, std::string& response);

#endif
