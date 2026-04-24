# C++ Multi-Threaded Chatroom

A robust, multi-threaded C++ chatroom application utilizing socket programming, mutex locks for thread safety, and a custom command system. This project features real-time communication, file transfers, and user authentication.

## 🚀 Features

- **Multi-threaded Architecture**: Efficiently handles multiple concurrent clients using `pthread` and `poll`.
- **Command System**: Integrated slash commands for enhanced user interaction.
- **File Transfer**: Zero-copy file transfer capability using `sendfile` (supports both macOS and Linux).
- **Authentication**: Secure user login and registration system with persistent storage.
- **Thread Safety**: Robust resource management using mutex locks to prevent race conditions.
- **Priority Messaging**: Priority-based message scheduling for system and direct notifications.
- **Customization**: Client-side text color customization.
- **Logging**: Automated chat logging to `chat_log.txt`.

## 🛠️ Installation & Compilation

### Prerequisites
- GCC/G++ compiler
- POSIX-compliant system (macOS or Linux)
- `pthread` library

### Compilation

Compile the **Server**:
```bash
g++ server.cpp commands.cpp auth.cpp -o server -lpthread
```

Compile the **Client**:
```bash
g++ client.cpp -o client -lpthread
```

## 📖 Usage

1. **Start the Server**:
   ```bash
   ./server
   ```
   The server starts on port `8090` by default.

2. **Run the Client**:
   ```bash
   ./client
   ```
   Connects to `127.0.0.1:8090`.

3. **Authenticate**:
   Upon connecting, use `/login <username> <password>` or `/register <username> <password>`.

## 💬 Slash Commands

| Command | Description |
| :--- | :--- |
| `/help` | Display all available commands |
| `/users` | List all currently online users |
| `/rename <new_name>` | Change your display name |
| `/msg <user> <message>` | Send a private message to a specific user |
| `/color <0-5>` | Change your chat text color |
| `/sendfile <user> <path>` | Send a file to another user |
| `/accept <filename>` | Accept and download a received file |
| `/quit` | Disconnect and exit the chat |

## 🏗️ Technical Highlights

- **Zero-Copy I/O**: Utilizes `sendfile` for efficient file transfers by minimizing kernel-user space context switching.
- **Modular Design**: Separated command logic (`commands.cpp`) and authentication (`auth.cpp`) for better maintainability.
- **Mutex Synchronization**: Ensures thread-safe access to the global client list and log queues.
- **Graceful Shutdown**: Handles user disconnects and server signals to ensure proper resource cleanup.

---

### Key Contributions & Refinements
This project is built on top of an existing open-source chatroom system. Key refinements include:
- **Command System Integration**: Added support for comprehensive slash commands.
- **Modularization**: Refactored command logic into a dedicated module for cleaner architecture.
- **Color Customization**: Implemented real-time client-side color changes.
- **Thread Safety Enhancements**: Wrapped shared resource access with mutex locks.
- **Graceful Disconnects**: Implemented proper cleanup for user exits.
- **Improved UI**: Polished output formatting and user-facing messages.
