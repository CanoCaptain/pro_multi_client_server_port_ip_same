#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <thread>
#include <atomic>

#define DEFAULT_PORT "40000"
#define DEFAULT_IP "127.0.0.1"
#define BUFFER_SIZE 1024

std::atomic<bool> clientRunning(true);

// Thread nhận tin nhắn từ server
void ReceiveMessages(SOCKET socket) {
    char buffer[BUFFER_SIZE];
    
    while (clientRunning) {
        int bytesReceived = recv(socket, buffer, BUFFER_SIZE - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::cout << buffer;
        }
        else if (bytesReceived == 0) {
            std::cout << "\n[SERVER] Da ngat ket noi.\n";
            clientRunning = false;
            break;
        }
        else {
            if (clientRunning) {
                std::cerr << "\n[ERROR] Ket noi bi loi.\n";
            }
            clientRunning = false;
            break;
        }
    }
}

int main() {
    WSADATA wsaData;
    SOCKET connectSocket = INVALID_SOCKET;
    struct addrinfo *result = NULL, *ptr = NULL, hints;
    
    // Khởi tạo Winsock
    int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        std::cerr << "WSAStartup failed: " << iResult << std::endl;
        return 1;
    }
    
    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    
    // Resolve server address
    iResult = getaddrinfo(DEFAULT_IP, DEFAULT_PORT, &hints, &result);
    if (iResult != 0) {
        std::cerr << "getaddrinfo failed: " << iResult << std::endl;
        WSACleanup();
        return 1;
    }
    
    // Kết nối đến server
    for (ptr = result; ptr != NULL; ptr = ptr->ai_next) {
        connectSocket = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
        if (connectSocket == INVALID_SOCKET) {
            std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
            WSACleanup();
            return 1;
        }
        
        iResult = connect(connectSocket, ptr->ai_addr, (int)ptr->ai_addrlen);
        if (iResult == SOCKET_ERROR) {
            closesocket(connectSocket);
            connectSocket = INVALID_SOCKET;
            continue;
        }
        break;
    }
    
    freeaddrinfo(result);
    
    if (connectSocket == INVALID_SOCKET) {
        std::cerr << "Khong the ket noi den server!\n";
        WSACleanup();
        return 1;
    }
    
    std::cout << "=======================================\n";
    std::cout << "CLIENT CHAT\n";
    std::cout << "Da ket noi den server " << DEFAULT_IP << ":" << DEFAULT_PORT << "\n";
    std::cout << "=======================================\n";
    std::cout << "CAC LENH HO TRO:\n";
    std::cout << "  /name <ten>     - Doi ten hien thi\n";
    std::cout << "  /list           - Hien thi nguoi dang online\n";
    std::cout << "  /whis <id> <msg>- Gui tin nhan rieng\n";
    std::cout << "  /quit           - Thoat\n";
    std::cout << "=======================================\n\n";
    
    // Tạo thread nhận tin nhắn
    std::thread receiveThread(ReceiveMessages, connectSocket);
    
    // Vòng lặp gửi tin nhắn
    std::string message;
    while (clientRunning) {
        std::getline(std::cin, message);
        
        if (!clientRunning) break;
        
        if (!message.empty()) {
            message += "\n";
            iResult = send(connectSocket, message.c_str(), (int)message.length(), 0);
            
            if (iResult == SOCKET_ERROR) {
                std::cerr << "send failed: " << WSAGetLastError() << std::endl;
                break;
            }
            
            if (message.substr(0, 5) == "/quit") {
                clientRunning = false;
                break;
            }
        }
    }
    
    // Dừng thread nhận tin nhắn
    clientRunning = false;
    closesocket(connectSocket);
    
    if (receiveThread.joinable()) {
        receiveThread.join();
    }
    
    WSACleanup();
    std::cout << "Da thoat chuong trinh.\n";
    
    return 0;
}