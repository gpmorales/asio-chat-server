#pragma once

#include <boost/asio.hpp>
#include "chat/room.hpp"

// A Server accepts client connections.
// For each accepted connection, it creates a Session and gives it to a Room.

// To create a session, we must first start an operation like async_accept with a callback
// We then call io_context.run() on a thread, which is are event loop that waits
// until the kernel reports a finished operation, then runs each

namespace chat {

	constexpr static uint16_t MIN_ROOMS_SUPPORTED = 10;

	class Server {
		//std::unordered_map<boost::uuids::uuid, Room> roomsById_{};
		std::unique_ptr<Room> room_;
		boost::asio::io_context &ioContext_;
		boost::asio::ip::tcp::acceptor acceptor_;

	public:
		Server(boost::asio::io_context &ioContext);

		void acceptClientSessions();
	};
}
