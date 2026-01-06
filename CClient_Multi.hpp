#ifndef CLIENT_MULTI__H
#define CLIENT_MULTI__H
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <thread>
#include <atomic>

#define DEFAULT_PORT "40000"
#define DEFAULT_IP "127.0.0.1"
#define BUFFER_SIZE 1024

using namespace std;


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


class CClient_Multi
{
private:
    WSADATA wsaData;
    SOCKET connectSocket = INVALID_SOCKET;
    struct addrinfo *result = NULL, *ptr = NULL, hints;
    std::thread receiveThread;
public:
    CClient_Multi(/* args */);
    ~CClient_Multi();


public:
    //tao client ket noi den server voi ip va port trung nhau
    bool Create_Multi_client(std::string IP = DEFAULT_IP, std::string Port = DEFAULT_PORT){
            // Khởi tạo Winsock
            int iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
            if (iResult != 0) {
                std::cerr << "WSAStartup failed: " << iResult << std::endl;
                return false;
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
                return false;
            }
            
            // Kết nối đến server
            for (ptr = result; ptr != NULL; ptr = ptr->ai_next) {
                connectSocket = socket(ptr->ai_family, ptr->ai_socktype, ptr->ai_protocol);
                if (connectSocket == INVALID_SOCKET) {
                    std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
                    WSACleanup();
                    return false;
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
                return false;
            }
            return true;
    }

    // Tạo thread nhận tin nhắn
    void Run_Thread_Recv(){ 
     std::thread receiveThread(ReceiveMessages, connectSocket);
         // Dừng thread nhận tin nhắn
        if (receiveThread.joinable()) {
            receiveThread.join();
        }
         close_Client();
    }
   
    void Run_Send(std::string &message){
        // Vòng lặp gửi tin nhắn
        while (clientRunning) {
            if (!clientRunning) break;
            
            if (!message.empty()) {
                message += "\n";
            int iResult = send(connectSocket, message.c_str(), (int)message.length(), 0);
                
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
    } // end send

    // close
    void close_Client(){
       
        clientRunning = false;
        closesocket(connectSocket);
        WSACleanup();
     std::cout << "Da thoat chuong trinh.\n";
    }

}; //end class

CClient_Multi::CClient_Multi(/* args */)
{
}

CClient_Multi::~CClient_Multi()
{
    close_Client();
}









#endif



