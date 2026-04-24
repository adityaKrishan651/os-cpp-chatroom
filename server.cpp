#include "commands.h"
#include "server_types.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <queue>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
#ifdef __APPLE__
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/uio.h>
#else
#include <sys/sendfile.h>
#endif
#include <fcntl.h>
#include <sys/stat.h>

#define MAX_CLIENTS 50
#define BUFFER_SIZE 1024
#define SERVER_PORT 8090

std::vector<std::shared_ptr<ClientInfo>> clients;
std::mutex clientsMutex;

// ANSI color codes for different users
const std::string COLORS[] = {
    "\033[1;31m", // Red
    "\033[1;32m", // Green
    "\033[1;33m", // Yellow
    "\033[1;34m", // Blue
    "\033[1;35m", // Magenta
    "\033[1;36m", // Cyan
};
const std::string RESET = "\033[0m";
const std::string GRAY = "\033[90m";
const int NUM_COLORS = 6;

std::string colorize(const std::string &name, int sockfd) {
  int colorIdx = sockfd % NUM_COLORS;
  return COLORS[colorIdx] + name + RESET;
}

std::queue<std::string> logQueue;
std::mutex logMutex;
std::atomic<bool> running{true};
std::condition_variable dispatcherCond;
std::atomic<bool> messagesPending{false};

void *loggingThread(void *arg) {
  std::ofstream logFile("chat_log.txt", std::ios::app);
  while (running) {
    std::string msg;
    {
      std::lock_guard<std::mutex> lock(logMutex);
      if (!logQueue.empty()) {
        msg = logQueue.front();
        logQueue.pop();
      }
    }
    if (!msg.empty()) {
      logFile << msg << "\n";
      logFile.flush();
    }
    usleep(10000);
  }
  return nullptr;
}

void broadcastMessage(const std::string &msg, int excludeFd = -1,
                      Priority p = Priority::NORMAL) {
  std::lock_guard<std::mutex> lock(clientsMutex);
  for (auto &client : clients) {
    if (client->sockfd != excludeFd) {
      std::lock_guard<std::mutex> qLock(client->queueMutex);
      client->messageQueue.push({p, msg});
      messagesPending = true;
    }
  }
  dispatcherCond.notify_one();
}

void enqueueMessage(std::shared_ptr<ClientInfo> client, const std::string &msg,
                    Priority p) {
  {
    std::lock_guard<std::mutex> qLock(client->queueMutex);
    client->messageQueue.push({p, msg});
  }
  messagesPending = true;
  dispatcherCond.notify_one();
}

void *dispatcherThreadFunc(void *arg) {
  while (running) {
    std::unique_lock<std::mutex> lock(clientsMutex);
    dispatcherCond.wait(
        lock, [] { return messagesPending.load() || !running.load(); });
    if (!running)
      break;

    messagesPending = false;

    // Iterate through clients and send their messages
    for (auto &client : clients) {
      std::lock_guard<std::mutex> qLock(client->queueMutex);
      while (!client->messageQueue.empty()) {
        auto msg = client->messageQueue.top();
        client->messageQueue.pop();
        send(client->sockfd, msg.payload.c_str(), msg.payload.size(), 0);
      }
    }
  }
  return nullptr;
}

void *clientHandler(void *arg) {
  int clientSock = (intptr_t)arg;
  char buffer[BUFFER_SIZE];
  std::string name = "User" + std::to_string(clientSock);
  std::shared_ptr<ClientInfo> currentClient =
      std::make_shared<ClientInfo>(clientSock, name);

  {
    std::lock_guard<std::mutex> lock(clientsMutex);
    clients.push_back(currentClient);
  }

  std::cout << colorize(name, clientSock) << " connected (fd=" << clientSock
            << ")\n"
            << std::flush;

  // Prompt for auth
  std::string authPrompt =
      "Welcome! Please /login <user> <pass> or /register <user> <pass>.\n";
  enqueueMessage(currentClient, authPrompt, Priority::SYSTEM);

  while (true) {
    memset(buffer, 0, BUFFER_SIZE);
    int bytesRead = recv(clientSock, buffer, BUFFER_SIZE - 1, 0);
    if (bytesRead <= 0)
      break;

    std::string msg(buffer, bytesRead);
    std::vector<std::string> userNames;
    {
      std::lock_guard<std::mutex> lock(clientsMutex);
      for (auto &c : clients)
        userNames.push_back(c->name);
    }

    std::string cmdResponse;
    bool wasUnauthenticated =
        (currentClient->authState == AuthState::UNAUTHENTICATED);

    if (msg[0] == '/') {
      if (msg.rfind("/file_transfer ", 0) == 0) { // Starts with /file_transfer
        if (currentClient->authState != AuthState::AUTHENTICATED) {
          enqueueMessage(currentClient,
                         "Error: Must be logged in to send files.\n",
                         Priority::SYSTEM);
        } else {
          std::istringstream iss(msg);
          std::string cmd, targetUser, filename;
          iss >> cmd >> targetUser >> filename;
          std::string content =
              msg.substr(msg.find(filename) + filename.length() + 1);

          // Save to uploads/
          std::string filepath = "uploads/" + filename;
          std::ofstream outfile(filepath, std::ios::binary);
          outfile.write(content.data(), content.size());
          outfile.close();

          // Notify target
          bool found = false;
          {
            std::lock_guard<std::mutex> lock(clientsMutex);
            for (auto &c : clients) {
              if (c->name == targetUser) {
                enqueueMessage(
                    c,
                    "\n\033[1;33m[FILE]\033[0m " + currentClient->name +
                        " sent you a file: " + filename + ". Type /accept " +
                        filename + " to download it.\n",
                    Priority::DIRECT);
                found = true;
                break;
              }
            }
          }
          if (found)
            enqueueMessage(currentClient, "File sent successfully.\n",
                           Priority::DIRECT);
          else
            enqueueMessage(currentClient, "Error: User not found.\n",
                           Priority::SYSTEM);
        }
      } else if (msg.rfind("/accept ", 0) == 0) {
        std::istringstream iss(msg);
        std::string cmd, filename;
        iss >> cmd >> filename;
        std::string filepath = "uploads/" + filename;
        int fd = open(filepath.c_str(), O_RDONLY);
        if (fd < 0) {
          enqueueMessage(currentClient, "Error: File not found.\n",
                         Priority::SYSTEM);
        } else {
          struct stat stat_buf;
          fstat(fd, &stat_buf);

          std::lock_guard<std::mutex> qLock(currentClient->queueMutex);

          // Send file header
          std::string header = "FILE_INCOMING|" + filename + "|" +
                               std::to_string(stat_buf.st_size) + "\n";
          send(clientSock, header.c_str(), header.size(), 0);

          // Use sendfile for zero-copy transfer
#ifdef __APPLE__
          off_t len = stat_buf.st_size;
          int res = sendfile(fd, clientSock, 0, &len, nullptr, 0);
          if (res < 0)
            perror("sendfile");
#else
          off_t offset = 0;
          sendfile(clientSock, fd, &offset, stat_buf.st_size);
#endif
          close(fd);
          enqueueMessage(currentClient, "File downloaded.\n", Priority::DIRECT);
        }
      } else if (handleCommand(msg, currentClient, userNames, cmdResponse)) {
        enqueueMessage(currentClient, cmdResponse, Priority::DIRECT);
        if (wasUnauthenticated &&
            currentClient->authState == AuthState::AUTHENTICATED) {
          broadcastMessage(
              GRAY + ">> " + colorize(currentClient->name, clientSock) + GRAY +
                  " has joined the chat" + RESET + "\n",
              clientSock, Priority::SYSTEM);
        }
      } else if (msg == "/quit") {
        break;
      } else {
        enqueueMessage(currentClient, "Error: Unknown command.\n",
                       Priority::SYSTEM);
      }
    } else {
      if (currentClient->authState != AuthState::AUTHENTICATED) {
        std::string err =
            "Error: You must /login or /register before chatting.\n";
        enqueueMessage(currentClient, err, Priority::SYSTEM);
      } else {
        std::string fullMsg =
            colorize(currentClient->name, clientSock) + ": " + msg + "\n";
        std::string selfMsg = GRAY + "You: " + msg + RESET + "\n";
        enqueueMessage(currentClient, selfMsg, Priority::NORMAL);
        {
          std::lock_guard<std::mutex> lock(logMutex);
          logQueue.push(fullMsg);
        }
        broadcastMessage(fullMsg, clientSock, Priority::NORMAL);
      }
    }

    if (msg == "/quit")
      break;
  }

  close(clientSock);
  {
    std::lock_guard<std::mutex> lock(clientsMutex);
    clients.erase(
        std::remove_if(clients.begin(), clients.end(),
                       [clientSock](const std::shared_ptr<ClientInfo> &c) {
                         return c->sockfd == clientSock;
                       }),
        clients.end());
  }
  std::cout << colorize(currentClient->name, clientSock) << " disconnected\n"
            << std::flush;
  broadcastMessage(GRAY + "<< " + colorize(currentClient->name, clientSock) +
                       GRAY + " has left" + RESET + "\n",
                   -1, Priority::SYSTEM);
  return nullptr;
}

int main() {
  int serverSock = socket(AF_INET, SOCK_STREAM, 0);
  if (serverSock < 0) {
    std::cerr << "Error: Could not create socket\n";
    return 1;
  }

  // Allow port reuse so we can restart quickly
  int opt = 1;
  setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  sockaddr_in serverAddr{};
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_port = htons(SERVER_PORT);
  serverAddr.sin_addr.s_addr = INADDR_ANY;

  if (bind(serverSock, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) <
      0) {
    std::cerr << "Error: Could not bind to port " << SERVER_PORT
              << ". Is it already in use?\n";
    close(serverSock);
    return 1;
  }

  if (listen(serverSock, MAX_CLIENTS) < 0) {
    std::cerr << "Error: listen() failed\n";
    close(serverSock);
    return 1;
  }

  pthread_t logThread;
  pthread_create(&logThread, nullptr, loggingThread, nullptr);

  pthread_t dispatcherThread;
  pthread_create(&dispatcherThread, nullptr, dispatcherThreadFunc, nullptr);

  std::cout << "Server started on port " << SERVER_PORT << "\n" << std::flush;

  struct pollfd fds[MAX_CLIENTS];
  fds[0].fd = serverSock;
  fds[0].events = POLLIN;
  int nfds = 1;

  while (true) {
    poll(fds, nfds, -1);
    if (fds[0].revents & POLLIN) {
      int clientSock = accept(serverSock, nullptr, nullptr);
      if (clientSock < 0) {
        std::cerr << "Error: accept() failed\n";
        continue;
      }
      pthread_t t;
      pthread_create(&t, nullptr, clientHandler, (void *)(intptr_t)clientSock);
      pthread_detach(t);
    }
  }

  running = false;
  pthread_join(logThread, nullptr);
  close(serverSock);
  return 0;
}
