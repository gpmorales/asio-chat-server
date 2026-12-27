#include "chat/server.hpp"

#include <iostream>

#include "chat/session.hpp"

namespace chat {

	Server::Server(boost::asio::io_context &ioContext) : ioContext_(ioContext), acceptor_(boost::asio::ip::tcp::acceptor(ioContext_)) {}

	void Server::doAccept() {
		acceptor_.async_accept(
			[this](const boost::system::error_code &errorCode, boost::asio::ip::tcp::socket socket) {
				if (errorCode.failed()) {
					std::cout << "Failed to accept Client initiated connection: " << errorCode.message() << "\n";
				}

				//push_back(std::make_unique<Room>());
				Room &room = *room_;

				// Created a shared reference that transfers the socket ownership and a room reference to the Session object
				// allocated in the heap. Passed by value to ensure callee gets a shared and living object
				room.addClientSession(std::make_shared<Session>(std::move(socket), room));
			}
		);
	}

}
