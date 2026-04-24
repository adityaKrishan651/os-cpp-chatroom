#include <arpa/inet.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include <netinet/in.h>
#include <pthread.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

#define BUFFER_SIZE 1024
#define SERVER_PORT 8090

int sockfd;

void *receiveMessages(void *arg) {
  char buffer[BUFFER_SIZE];
  while (true) {
    memset(buffer, 0, BUFFER_SIZE);
    int bytesRead = recv(sockfd, buffer, BUFFER_SIZE - 1, 0);
    if (bytesRead <= 0) {
      std::cout << "\nDisconnected from server.\n" << std::flush;
      break;
    }
    std::string incoming(buffer, bytesRead);
    if (incoming.rfind("FILE_INCOMING|", 0) == 0) {
      size_t pos1 = incoming.find('|');
      size_t pos2 = incoming.find('|', pos1 + 1);
      std::string filename = incoming.substr(pos1 + 1, pos2 - pos1 - 1);
      size_t pos3 = incoming.find('\n', pos2 + 1);
      size_t size = std::stoull(incoming.substr(pos2 + 1, pos3 - pos2 - 1));

      std::cout << "\033[2K\rDownloading " << filename << " (" << size
                << " bytes)...\n> " << std::flush;

      std::string outpath = "downloads/" + filename;
      std::ofstream outfile(outpath, std::ios::binary);

      if (pos3 + 1 < bytesRead) {
        outfile.write(buffer + pos3 + 1, bytesRead - pos3 - 1);
        size -= (bytesRead - pos3 - 1);
      }

      while (size > 0) {
        memset(buffer, 0, BUFFER_SIZE);
        int chunk =
            recv(sockfd, buffer, std::min((size_t)(BUFFER_SIZE - 1), size), 0);
        if (chunk <= 0)
          break;
        outfile.write(buffer, chunk);
        size -= chunk;
      }
      outfile.close();
      std::cout << "\033[2K\rDownloaded to " << outpath << "\n> " << std::flush;
    } else {
      std::cout << "\033[2K\r" << incoming << "> " << std::flush;
    }
  }
  return nullptr;
}

int main() {
  sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd < 0) {
    std::cerr << "Error: Could not create socket\n";
    return 1;
  }

  sockaddr_in serverAddr{};
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_port = htons(SERVER_PORT);
  inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

  if (connect(sockfd, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
    std::cerr << "Error: Could not connect to server on port " << SERVER_PORT
              << "\n";
    close(sockfd);
    return 1;
  }

  std::cout << "Connected to server on port " << SERVER_PORT << "\n";
  std::cout << "Type a message and press Enter. Commands: /users, /quit\n"
            << std::flush;

  pthread_t recvThread;
  pthread_create(&recvThread, nullptr, receiveMessages, nullptr);

  std::string msg;
  std::cout << "> " << std::flush;
  while (true) {
    std::getline(std::cin, msg);
    if (msg.empty()) {
      std::cout << "\033[1A\033[2K\r> "
                << std::flush; // Go up and clear if empty
      continue;
    }
    std::cout << "\033[1A\033[2K\r" << std::flush; // Hide the user's raw input

    if (msg.rfind("/sendfile ", 0) == 0) {
      std::istringstream iss(msg);
      std::string cmd, targetUser, filepath;
      iss >> cmd >> targetUser >> filepath;
      std::ifstream infile(filepath, std::ios::binary);
      if (!infile) {
        std::cout << "Error: Cannot open file " << filepath << "\n> "
                  << std::flush;
        continue;
      }
      std::string content((std::istreambuf_iterator<char>(infile)),
                          std::istreambuf_iterator<char>());
      size_t lastSlash = filepath.find_last_of("/\\");
      std::string filename = (lastSlash == std::string::npos)
                                 ? filepath
                                 : filepath.substr(lastSlash + 1);
      std::string packet =
          "/file_transfer " + targetUser + " " + filename + " " + content;
      send(sockfd, packet.c_str(), packet.size(), 0);
      std::cout << "Sending file...\n> " << std::flush;
      continue;
    }

    send(sockfd, msg.c_str(), msg.size(), 0);
    if (msg == "/quit")
      break;
  }

  pthread_cancel(recvThread);
  close(sockfd);
  return 0;
}
