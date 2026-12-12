#include "lib/LanInspector.hpp"

int main() {
    struct ifaddrs *ifaddr = nullptr;
    struct DefaultRoute route;
    struct in_addr gateway_ip;

    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        return 1;
    }

    populate_network_interface(ifaddr, &route);

    std::vector<Host> hosts =
        get_network_hosts(
            route.interface.ip,
            route.interface.netmask
        );

    if (!arp(&hosts, &route)) {
        freeifaddrs(ifaddr);
        return 1;
    }

    if (inet_pton(AF_INET, route.gateway.c_str(), &gateway_ip) != 1) {
        std::cerr << "Invalid gateway IP\n";
        return 1;
    }

    for (Host& host : hosts) {
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &host.ip, ip, sizeof(ip));

        if (host.ip.s_addr == route.interface.ip.s_addr)
        {
            host.status = HostStatus::LOCAL;
            host.mac = route.interface.mac;
        }
        else if (host.status == HostStatus::TIMEOUT)
            continue;
        else if (host.ip.s_addr == gateway_ip.s_addr)
            host.status = HostStatus::ROUTER;

        std::cout << ip << " - ";
        
        for (size_t i = 0; i < host.mac.size(); i++) {
            printf("%02X", host.mac[i]);

            if (i < host.mac.size() - 1)
                printf(":");
        }

        std::cout << " - ";

        if (host.status == HostStatus::ROUTER)
            std::cout << "ROUTER\n";
        else if (host.status == HostStatus::ACTIVE)
            std::cout << "ACTIVE\n";
        else if (host.status == HostStatus::LOCAL)
            std::cout << "LOCAL\n";

    }
    unsigned char buffer[65536];
    int fd = open_capture_socket(route.interface);

    if (fd >= 0) {
        ssize_t size = capture_packet(fd, buffer, sizeof(buffer));
        if (size < 0)
            perror("capture_packet");
        else
            std::cout << "Received " << size << " byte\n";
        close(fd);

    }

    freeifaddrs(ifaddr);

    return 0;
}