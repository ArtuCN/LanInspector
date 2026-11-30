#include "../lib/LanInspector.hpp"

int open_capture_socket(const NetworkInterface &interface) {
    int sockfd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    //htons host to network short convert a number 16 bit to byte order ex 0x0800 -> 08 00
    //this socket is configured to receive all low level data
    //AF PACKET make this socket work with network protocol packet level (maybe exists different types of sockets?)
    if (sockfd < 0) {
        perror("socket");
        return -1;
    }
    unsigned int interface_index = if_nametoindex(interface.name.c_str());

    if (interface_index == 0) {
        perror("if_nametoindex");
        close(sockfd);
        return -1;
    }
    struct sockaddr_ll address{};

    address.sll_family = AF_PACKET;
    address.sll_protocol = htons(ETH_P_ALL);
    address.sll_ifindex = interface_index;

    if (bind(sockfd, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) < 0) {
        perror("bind");
        close(sockfd);
        return -1;
    }


    return sockfd;
}

ssize_t capture_packet(int sockfd, unsigned char *buffer, size_t buffer_size) {
    return recvfrom(sockfd, buffer, buffer_size, 0, nullptr, nullptr);
}