#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>

#define DEFAULT_PORT "40000"
#define DEFAULT_IP "127.0.0.1"
#define BUFFER_SIZE 1024
#define MAX_CLIENTS 100

std::mutex clientMutex;
std::atomic<bool> serverRunning(true);

struct ClientInfo {
    SOCKET socket;
    int id;
    std::string username;
};

std::vector<ClientInfo> clients;

// Hàm gửi tin nhắn đến tất cả client (trừ người gửi)
void BroadcastMessage(const std::string& message, int senderId = -1) {
    std::lock_guard<std::mutex> lock(clientMutex);
    
    for (const auto& client : clients) {
        if (client.id != senderId && client.socket != INVALID_SOCKET) {
            send(client.socket, message.c_str(), message.length(), 0);
        }
    }
}

// Hàm gửi tin nhắn đến một client cụ thể
void SendToClient(SOCKET clientSocket, const std::string& message) {
    send(clientSocket, message.c_str(), message.length(), 0);
}

// Hàm xử lý từng client
void HandleClient(SOCKET clientSocket, int clientId) {
    char buffer[BUFFER_SIZE];
    std::string username = "Client_" + std::to_string(clientId);
    
    // Thêm client vào danh sách
    {
        std::lock_guard<std::mutex> lock(clientMutex);
        clients.push_back({clientSocket, clientId, username});
    }
    
    // Thông báo client mới kết nối
    std::string joinMsg = "[SERVER] " + username + " da ket noi!\n";
    std::cout << joinMsg;
    BroadcastMessage(joinMsg, clientId);
    
    // Gửi chào mừng đến client
    std::string welcomeMsg = "[SERVER] Chao mung den voi phong chat! Ban la " + username + 
                            "\n[SERVER] Su dung /name <ten> de doi ten\n[SERVER] Su dung /list de xem nguoi dang online\n";
    SendToClient(clientSocket, welcomeMsg);
    
    while (serverRunning) {
        // Nhận tin nhắn từ client
        int bytesReceived = recv(clientSocket, buffer, BUFFER_SIZE - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::string message(buffer);
            
            // Xử lý lệnh
            if (message.substr(0, 6) == "/name ") {
                // Đổi tên
                std::string newName = message.substr(6);
                newName.erase(newName.find_last_not_of(" \n\r\t") + 1);
                
                if (!newName.empty()) {
                    std::string oldName = username;
                    username = newName;
                    
                    // Cập nhật username trong danh sách
                    {
                        std::lock_guard<std::mutex> lock(clientMutex);
                        for (auto& client : clients) {
                            if (client.id == clientId) {
                                client.username = username;
                                break;
                            }
                        }
                    }
                    
                    std::string nameChangeMsg = "[SERVER] " + oldName + " da doi ten thanh " + username + "\n";
                    std::cout << nameChangeMsg;
                    BroadcastMessage(nameChangeMsg, clientId);
                    SendToClient(clientSocket, "[SERVER] Ban da doi ten thanh " + username + "\n");
                }
            }
            else if (message == "/list") {
                // Hiển thị danh sách client online
                std::lock_guard<std::mutex> lock(clientMutex);
                std::string listMsg = "[SERVER] Nguoi dang online (" + std::to_string(clients.size()) + "):\n";
                
                for (const auto& client : clients) {
                    if (client.socket != INVALID_SOCKET) {
                        listMsg += "  - " + client.username + " (ID: " + std::to_string(client.id) + ")\n";
                    }
                }
                
                SendToClient(clientSocket, listMsg);
            }
            else if (message.substr(0, 5) == "/whis ") {
                // Tin nhắn riêng: /whis <id> <tin nhan>
                size_t firstSpace = message.find(' ', 5);
                if (firstSpace != std::string::npos) {
                    try {
                        int targetId = std::stoi(message.substr(5, firstSpace - 5));
                        std::string whisperMsg = message.substr(firstSpace + 1);
                        
                        std::lock_guard<std::mutex> lock(clientMutex);
                        for (const auto& client : clients) {
                            if (client.id == targetId && client.socket != INVALID_SOCKET) {
                                std::string privateMsg = "[PRIVATE from " + username + "]: " + whisperMsg + "\n";
                                SendToClient(client.socket, privateMsg);
                                SendToClient(clientSocket, "[PRIVATE to " + client.username + "]: " + whisperMsg + "\n");
                                break;
                            }
                        }
                    }
                    catch (...) {
                        SendToClient(clientSocket, "[SERVER] ID khong hop le!\n");
                    }
                }
            }
            else if (message == "/quit") {
                break;
            }
            else {
                // Tin nhắn thông thường - gửi đến tất cả
                std::string formattedMsg = "[" + username + "]: " + message + "\n";
                std::cout << formattedMsg;
                BroadcastMessage(formattedMsg, clientId);
            }
        }
        else if (bytesReceived == 0) {
            // Client ngắt kết nối
            std::cout << "[SERVER] " << username << " da ngat ket noi.\n";
            break;
        }
        else {
            // Lỗi
            std::cerr << "[ERROR] recv failed for client " << clientId << ": " << WSAGetLastError() << std::endl;
            break;
        }
    }
    
    // Xóa client khỏi danh sách
    {
        std::lock_guard<std::mutex> lock(clientMutex);
        for (auto it = clients.begin(); it != clients.end(); ++it) {
            if (it->id == clientId) {
                closesocket(it->socket);
                clients.erase(it);
                break;
            }
        }
    }
    
    // Thông báo client thoát
    std::string leaveMsg = "[SERVER] " + username + " da roi khoi phong chat.\n";
    std::cout << leaveMsg;
    BroadcastMessage(leaveMsg);
}

int main() {
    WSADATA wsaData;
    SOCKET listenSocket = INVALID_SOCKET;
    struct addrinfo *result = NULL;
    struct addrinfo hints;
    
    // Khởi tạo Winsock
    int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        std::cerr << "WSAStartup failed: " << iResult << std::endl;
        return 1;
    }
    
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;
    
    // Resolve địa chỉ server
    iResult = getaddrinfo(DEFAULT_IP, DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        std::cerr << "getaddrinfo failed: " << iResult << std::endl;
        WSACleanup();
        return 1;
    }
    
    // Tạo socket lắng nghe
    listenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (listenSocket == INVALID_SOCKET) {
        std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
        freeaddrinfo(result);
        WSACleanup();
        return 1;
    }
    
    // Bind socket
    iResult = bind(listenSocket, result->ai_addr, (int)result->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        std::cerr << "bind failed: " << WSAGetLastError() << std::endl;
        freeaddrinfo(result);
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }
    
    freeaddrinfo(result);
    
    // Lắng nghe kết nối
    iResult = listen(listenSocket, SOMAXCONN);
    if (iResult == SOCKET_ERROR) {
        std::cerr << "listen failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }
    
    std::cout << "=======================================\n";
    std::cout << "SERVER CHAT MULTI-CLIENT\n";
    std::cout << "Dia chi: " << DEFAULT_IP << ":" << DEFAULT_PORT << "\n";
    std::cout << "=======================================\n";
    std::cout << "Server dang lang nghe...\n";
    std::cout << "Nhap 'exit' de thoat server.\n\n";
    
    std::vector<std::thread> clientThreads;
    int clientCounter = 0;
    
    // Thread xử lý lệnh server
    std::thread serverCmdThread([&]() {
        std::string cmd;
        while (serverRunning) {
            std::getline(std::cin, cmd);
            if (cmd == "exit") {
                serverRunning = false;
                std::cout << "Dang dong server...\n";
                break;
            }
            else if (cmd == "/clients") {
                std::lock_guard<std::mutex> lock(clientMutex);
                std::cout << "So client dang ket noi: " << clients.size() << std::endl;
                for (const auto& client : clients) {
                    std::cout << "  - ID: " << client.id << ", Name: " << client.username << std::endl;
                }
            }
            else if (cmd.substr(0, 8) == "/broadcast ") {
                std::string msg = cmd.substr(8);
                std::string serverMsg = "[SERVER]: " + msg + "\n";
                std::cout << serverMsg;
                BroadcastMessage(serverMsg);
            }
        }
    });
    
    // Vòng lặp chấp nhận kết nối
    while (serverRunning) {
        // Chấp nhận kết nối mới
        SOCKET clientSocket = accept(listenSocket, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) {
            if (serverRunning) {
                std::cerr << "accept failed: " << WSAGetLastError() << std::endl;
            }
            continue;
        }
        
        // Giới hạn số client
        {
            std::lock_guard<std::mutex> lock(clientMutex);
            if (clients.size() >= MAX_CLIENTS) {
                std::string rejectMsg = "[SERVER] Phong chat da day! Vui long thu lai sau.\n";
                send(clientSocket, rejectMsg.c_str(), rejectMsg.length(), 0);
                closesocket(clientSocket);
                continue;
            }
        }
        
        // Tạo thread xử lý client mới
        int clientId = ++clientCounter;
        clientThreads.emplace_back(HandleClient, clientSocket, clientId);
        
        std::cout << "[SERVER] Client #" << clientId << " da ket noi. Tong so client: " 
                  << clients.size() + 1 << std::endl;
    }
    
    // Đóng tất cả kết nối client
    {
        std::lock_guard<std::mutex> lock(clientMutex);
        std::string shutdownMsg = "[SERVER] Server dang dong...\n";
        for (auto& client : clients) {
            if (client.socket != INVALID_SOCKET) {
                send(client.socket, shutdownMsg.c_str(), shutdownMsg.length(), 0);
                closesocket(client.socket);
            }
        }
        clients.clear();
    }
    
    // Đóng socket lắng nghe
    closesocket(listenSocket);
    
    // Chờ tất cả thread client kết thúc
    for (auto& thread : clientThreads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    
    // Chờ thread lệnh server kết thúc
    if (serverCmdThread.joinable()) {
        serverCmdThread.join();
    }
    
    WSACleanup();
    std::cout << "Server da dong.\n";
    
    return 0;
}