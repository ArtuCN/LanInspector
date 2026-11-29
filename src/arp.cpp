
#include "../lib/LanInspector.hpp"

bool arp(std::vector<Host> *hosts, struct DefaultRoute *route) {
    if (hosts == nullptr || route == nullptr)
        return false;

    int sockfd = open_arp_socket();

    if (sockfd < 0)
        return false;

    std::vector<Frame> arps;

    for (size_t i = 0; i < hosts->size(); i++) {
        arps.push_back(
            create_arp_request(route->interface, (*hosts)[i].ip)
        );
    }
    for (size_t i = 0; i < arps.size(); i++) {
        int res = send_arp_request(sockfd, &route->interface,  &arps[i]);
        if (res < 0) {
            perror("send arp request has failed");
            close(sockfd);
            return false ;
        }
    }

    if (receive_arp_response(sockfd, hosts, 5000) < 0) {
        close(sockfd);
        return false;
    }

    close(sockfd);

    return true;
}


Frame create_arp_request(
    const NetworkInterface& interface,
    const struct in_addr& target_ip
) {
    Frame frame{};

    // Ethernet header
    memset(frame.ethernet.h_dest, 0xFF, ETH_ALEN);

    memcpy(
        frame.ethernet.h_source,
        interface.mac.data(),
        ETH_ALEN
    );

    frame.ethernet.h_proto = htons(ETH_P_ARP);

    // ARP packet
    frame.arp.arp_hrd = htons(ARPHRD_ETHER);
    frame.arp.arp_pro = htons(ETH_P_IP);
    frame.arp.arp_hln = ETH_ALEN;
    frame.arp.arp_pln = sizeof(struct in_addr);
    frame.arp.arp_op = htons(ARPOP_REQUEST);

    memcpy(
        frame.arp.arp_sha,
        interface.mac.data(),
        ETH_ALEN
    );

    memcpy(
        frame.arp.arp_spa,
        &interface.ip.s_addr,
        4
    );

    memset(frame.arp.arp_tha, 0, ETH_ALEN);

    memcpy(
        frame.arp.arp_tpa,
        &target_ip.s_addr,
        4
    );

    return frame;
}


int send_arp_request(
    int sockfd,
    const NetworkInterface *interface,
    const Frame *frame
) {
    if (sockfd < 0 || interface == nullptr || frame == nullptr)
        return -1;

    unsigned int interface_index =
        if_nametoindex(interface->name.c_str());

    if (interface_index == 0)
        return -1;

    struct sockaddr_ll socket_address{};

    socket_address.sll_family = AF_PACKET;
    socket_address.sll_protocol = htons(ETH_P_ARP);
    socket_address.sll_ifindex = interface_index;
    socket_address.sll_halen = ETH_ALEN;

    memset(
        socket_address.sll_addr,
        0xFF,
        ETH_ALEN
    );

    int res = sendto(
        sockfd,
        frame,
        sizeof(Frame),
        0,
        reinterpret_cast<struct sockaddr*>(&socket_address),
        sizeof(socket_address)
    );

    if (res < 0) {
        perror("sendto");
        return -1;
    }

    return res;
}


int open_arp_socket()
{
    int sockfd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ARP));

    if (sockfd < 0) {
        perror("socket");
        return -1;
    }

    return sockfd;
}

int receive_arp_response(
    int sockfd,
    std::vector<Host>* hosts,
    int timeout_ms
) {

    if (sockfd < 0 || hosts == nullptr)
        return -1;

    auto deadline =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeout_ms);

    struct pollfd pfd{};
    pfd.fd = sockfd;
    pfd.events = POLLIN;

    while (true) {
        Frame response{};
        auto now = std::chrono::steady_clock::now();
        int remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
        if (remaining <= 0)
            break ;
        int ready = poll(&pfd, 1, remaining);
        std::cout << "[DEBUG] poll() = " << ready << std::endl;
        if (ready == 0)
            break;

        if (ready < 0) {
            perror("poll");
            return -1;
        }
    
        ssize_t received = recvfrom(
            sockfd,
            &response,
            sizeof(response),
            0,
            nullptr,
            nullptr
        );
        std::cout << "[DEBUG] Pacchetto ricevuto: "
          << received << " bytes" << std::endl;
        if (received < 0) {
            if (errno == EINTR)
                continue;

            perror("recvfrom");
            return -1;
        }

        if (received < static_cast<ssize_t>(sizeof(Frame)))
            continue;

        std::cout << "[DEBUG] ARP OP: "
                << ntohs(response.arp.arp_op)
                << std::endl;

        char sender_ip_str[INET_ADDRSTRLEN];

        inet_ntop(
            AF_INET,
            response.arp.arp_spa,
            sender_ip_str,
            sizeof(sender_ip_str)
        );

        std::cout << "[DEBUG] Sender IP: "
                << sender_ip_str
                << std::endl;


        if (std::string(sender_ip_str) == "10.186.167.167") {
            std::cout << "[DEBUG] Ricevuto pacchetto da "
                    << sender_ip_str << std::endl;
        }
        if (ntohs(response.arp.arp_op) != ARPOP_REPLY)
            continue;
        if (ntohs(response.ethernet.h_proto) != ETH_P_ARP)
            continue;
        if (response.arp.arp_pln != sizeof(struct in_addr))
            continue;
        if (ntohs(response.arp.arp_hrd) != ARPHRD_ETHER)
            continue;
        if (ntohs(response.arp.arp_pro) != ETH_P_IP)
            continue;
        if (response.arp.arp_hln != ETH_ALEN)
            continue;
        struct in_addr sender_ip{};

        memcpy(
            &sender_ip.s_addr,
            response.arp.arp_spa,
            sizeof(sender_ip.s_addr)
        );
        for (Host& host : *hosts) {
            if (host.ip.s_addr == sender_ip.s_addr) {
                std::cout << "[DEBUG] Host ACTIVE: "
                  << sender_ip_str << std::endl;
                host.status = HostStatus::ACTIVE;
                break;
            }
        }


    }
    for (Host& host : *hosts) {
        if (host.status == HostStatus::PENDING) {
            host.status = HostStatus::TIMEOUT;
        }
    }
    return 0;
}


//tutti i possibili hosts che possono esistere vengono ottenuti con questa funzione

std::vector<Host> get_network_hosts(
    struct in_addr ip,
    struct in_addr netmask
) {
    std::vector<Host> hosts;

    uint32_t local_ip = ntohl(ip.s_addr);
    uint32_t mask = ntohl(netmask.s_addr);

    uint32_t network = local_ip & mask;
    uint32_t broadcast = network | ~mask;

    for (uint32_t addr = network + 1; addr < broadcast; addr++) {

        if (addr == local_ip)
            continue;

        struct in_addr host{};
        host.s_addr = htonl(addr);

        Host new_host{};

        new_host.ip = host;
        new_host.status = HostStatus::PENDING;

        hosts.push_back(new_host);
    }

    return hosts;
}
