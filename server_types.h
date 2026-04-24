#ifndef SERVER_TYPES_H
#define SERVER_TYPES_H

#include <string>
#include <queue>
#include <mutex>
#include <memory>

enum class AuthState {
    UNAUTHENTICATED,
    AUTHENTICATED
};

enum class Priority {
    SYSTEM = 0, // Highest priority
    DIRECT = 1,
    NORMAL = 2  // Lowest priority
};

struct Message {
    Priority priority;
    std::string payload;

    // priority_queue is a max-heap, we want SYSTEM (0) to be at the top
    bool operator<(const Message& other) const {
        return static_cast<int>(priority) > static_cast<int>(other.priority);
    }
};

struct ClientInfo {
    int sockfd;
    std::string name;
    AuthState authState = AuthState::UNAUTHENTICATED;
    std::priority_queue<Message> messageQueue;
    std::mutex queueMutex;

    ClientInfo(int fd, const std::string& n) : sockfd(fd), name(n) {}
    // Delete copy/move because of mutex
    ClientInfo(const ClientInfo&) = delete;
    ClientInfo& operator=(const ClientInfo&) = delete;
};

#endif
