#include "message.hpp"
#include <iostream>
#include <thread>
#include <boost/asio.hpp>

using boost::asio::ip::tcp;

void async_read(tcp::socket &socket){
    auto buffer = std::make_shared<boost::asio::streambuf>();
    boost::asio::async_read_until(socket, *buffer, "\n",
        [&socket, buffer](boost::system::error_code ec, std::size_t) {
            if(!ec){
                std::istream is(buffer.get());
                std::string received;
                std::getline(is, received);
                std::cout << "Server: " << received << std::endl;
                async_read(socket);                       // keep reading
            } else if (ec == boost::asio::error::operation_aborted) {
                // we closed the socket ourselves (/quit), so nothing to report
            } else {
                std::cout << "\nServer closed the connection." << std::endl;
                boost::system::error_code ignored;
                socket.close(ignored);
            }
            // no async_read() on error, so io_context.run() returns
        });
}

int main(int argc, char* argv[]){
    if(argc < 3){
        std::cerr << "Usage : clientApp <host> <port>" << std::endl;
        return 1;
    }

    boost::asio::io_context io_context;
    tcp::socket socket(io_context);
    tcp::resolver resolver(io_context);
    
    try
    {
        boost::asio::connect(socket, resolver.resolve(argv[1], argv[2]));
    }
    catch(const std::exception& e)
    {
        std::cerr << "Could not connect to " << argv[1] << ":" << argv[2] << "( " << e.what() << " )" << std::endl;
        return 1; 
    }
    

    async_read(socket);

std::thread t([&io_context, &socket]() {
    while (true) {
        std::cout << "Enter message: " << std::flush;
        std::string data;
        if (!std::getline(std::cin, data) || data == "/quit") {   // /quit or Ctrl+D
            boost::asio::post(io_context, [&socket]() {
                boost::system::error_code ignored;
                socket.shutdown(tcp::socket::shutdown_both, ignored);
                socket.close(ignored);   // makes the pending read stop
            });
            break;
        }
        data += "\n";
        boost::asio::post(io_context, [&socket, data]() {
            boost::system::error_code ec;
            boost::asio::write(socket, boost::asio::buffer(data), ec);   // no exception
            if (ec) std::cerr << "Send failed: " << ec.message() << std::endl;
        });
    }
});

io_context.run();      // returns once there is no more reading to do
t.detach();            // don't wait for the input thread; it may be stuck on getline
std::cout << "Disconnected." << std::endl;
return 0;

}
