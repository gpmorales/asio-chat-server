#include "chat/server.hpp"
#include <iostream>
#include "chat/client_session.hpp"

namespace chat {

	constexpr static uint64_t SERVER_PORT = 8080;

	Server::Server(boost::asio::io_context &ioContext) :
		room_(std::make_unique<Room>()),
		ioContext_(ioContext),
		acceptor_(ioContext_, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), SERVER_PORT)) {
	}

	void Server::acceptClientSessions() {
		acceptor_.async_accept(
			[this](const boost::system::error_code &errorCode, boost::asio::ip::tcp::socket socket) {
				if (errorCode.failed()) {
					std::cout << "Failed to accept Client initiated connection: " << errorCode.message() << "\n";
					acceptClientSessions();
					return;
				}

				try {
					std::cout << "Accepted Client initiated connection from IP address: " <<  socket.remote_endpoint().address().to_string() << "\n";
				} catch (const boost::system::system_error& e) {
					std::cout << " Failed to log client remote endpoint details: " << e.what() << "\n";
				}

				// TODO future impl, create Rooms using uuid, then enforce clients to send an initial identity message
				//push_back(std::make_unique<Room>());
				Room& room = *room_;

				// Created a shared reference that transfers the socket ownership and a room reference to the Session object
				// allocated in the heap. Passed by value to ensure callee gets a shared and living object
				room.addClientSession(std::make_shared<ClientSession>(std::move(socket), room));

				// Keep listening for more incoming client connections
				acceptClientSessions();
			}
		);
	}

}
