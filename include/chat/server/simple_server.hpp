#pragma once

#include <iostream>
#include <boost/asio.hpp>
#include "server_interface.hpp"
#include "../session/client_session.hpp"
#include "../room/room.hpp"

// A Server accepts client connections.
// For each accepted connection, it creates a Session and gives it to a Room.

// To create a session, we must first start an operation like async_accept with a callback
// We then call io_context.run() on a thread, which is an event loop that waits
// until the kernel reports a finished operation, then runs every appropriate callback and halts when done

// For now the only responsibility a Server must implement is accepting client TCP connections
// and capturing the corresponding socket details

namespace chat::server {

	constexpr static uint64_t SERVER_PORT = 8080;

	class SimpleServer: public ServerInterface {

		std::unordered_map<boost::uuids::uuid, Room> roomsById_;
		boost::asio::io_context &ioContext_;
		boost::asio::ip::tcp::acceptor acceptor_;

	public:

		SimpleServer(boost::asio::io_context& ioContext):
			ioContext_(ioContext),
			acceptor_(ioContext_, boost::asio::ip::tcp::endpoint(boost::asio::ip::tcp::v4(), SERVER_PORT)) {
		}

		void acceptClientSessions() override {
			acceptor_.async_accept(
				[this](const boost::system::error_code &errorCode, boost::asio::ip::tcp::socket socket) {
					if (errorCode.failed()) {
						std::cerr << "Failed to accept Client initiated connection: " << errorCode.message() << "\n";
						acceptClientSessions();
						return;
					}

					try {
						std::cout << "Accepted Client initiated connection from IP address: " <<  socket.remote_endpoint().address().to_string() << "\n";
					} catch (const boost::system::system_error& e) {
						std::cerr << " Failed to log client remote endpoint details: " << e.what() << "\n";
					}

					// TODO future impl, create Rooms using uuid, then enforce clients to send an initial identity message
					//push_back(std::make_unique<Room>());
					Room& room = roomsById_.begin()->second;

					// Create a shared reference that transfers the socket ownership and provides a Room reference
					std::shared_ptr<session::ClientSession> clientSession = std::make_shared<session::ClientSession>(std::move(socket), room);
					room.addClientSession(std::move(clientSession));

					// Keep listening for more incoming client connections
					acceptClientSessions();
				}
			);
		}

	private:

	};
}
