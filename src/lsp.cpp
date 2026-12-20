#include "tesselate/Server/Server.hpp"
#include "tesselate/Server/Transport.hpp"

#include <cstdio>
#include <exception>
#include <iostream>

auto main() -> int
{
    std::ios::sync_with_stdio(false);
    try
    {
        Transport transport(std::cin, std::cout);
        Server server(transport);
        return server.run();
    }
    catch (const std::exception& error)
    {
        std::fputs("error: ", stderr);
        std::fputs(error.what(), stderr);
        std::fputs("\n", stderr);
    }
    return 84;
}
