#include "lib/LanInspector.hpp"

int main() {
    struct ifaddrs *ifaddr = nullptr;
    struct DefaultRoute route;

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
    for (const Host& host : hosts) {
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &host.ip, ip, sizeof(ip));

        if (std::string(ip) != "10.186.167.167")
            continue;

        if (host.status == HostStatus::TIMEOUT)
            continue;

        std::cout << ip << " - ACTIVE\n";
    }
    freeifaddrs(ifaddr);

    return 0;
}