
#ifndef LANINSPECTOR_HPP
#define LANINSPECTOR_HPP

#include <sys/types.h>
#include <sys/socket.h>
#include <linux/if_ether.h>
#include <stdlib.h>
#include <ifaddrs.h>
#include <stdio.h>
#include <arpa/inet.h>
#include <string.h>
#include <cstdio>
#include <sstream>
#include <array>
#include <netpacket/packet.h>
#include <vector>
#include <cstdint>
#include <unistd.h>
#include <net/if.h>
#include <netinet/if_ether.h>
#include <iostream>
#include <poll.h>
#include <chrono>
#include <cerrno>

enum class HostStatus {
    PENDING,
    ACTIVE,
    TIMEOUT,
    ROUTER,
    LOCAL
};

struct NetworkInterface {
    std::string name;
    struct in_addr ip{};
    struct in_addr netmask{};
    std::array<unsigned char, 6> mac{};

    void print() const;
};

struct Host {
    struct in_addr ip;
    std::array<unsigned char, 6> mac{};
    HostStatus status;
};

struct DefaultRoute {
    std::string gateway;
    NetworkInterface interface;
};

struct Frame {
    struct ethhdr ethernet;
    struct ether_arp arp;
};

struct sockaddr_in *populate_network_interface(
    struct ifaddrs *ifaddr,
    struct DefaultRoute *route
);

int get_router_interface_name(struct DefaultRoute *route);

// arp.cpp

int open_arp_socket();

Frame create_arp_request(
    const NetworkInterface& interface,
    const struct in_addr& target_ip
);

int send_arp_request(
    int sockfd,
    const NetworkInterface *interface,
    const Frame *frame
);

int receive_arp_response(
    int sockfd,
    std::vector<Host>* hosts,
    int timeout_ms
);

std::vector<Host> get_network_hosts(
    struct in_addr ip,
    struct in_addr netmask
);

bool arp(
    std::vector<Host> *hosts,
    struct DefaultRoute *route
);

//capture
ssize_t capture_packet(int sockfd, unsigned char *buffer, size_t buffer_size);
int open_capture_socket(const NetworkInterface &interface);


#endif
