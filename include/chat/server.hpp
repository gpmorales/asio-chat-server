#pragma once

#include <memory>

#include <boost/asio.hpp>

#include "chat/room.hpp"
#include "chat/session.hpp"

// A Server accepts client connections.
// For each accepted connection, it creates a Session and gives it to a Room.

// To create a session, we must first start an operation like async_accept with a callback
// We then call io_context.run() on a thread, which is are event loop that waits
// until the kernel reports a finished operation, then runs each

namespace chat {

	class Server {

		// TODO
		// Use buckets for number of client connections to delegate connections to rooms with less sessions
		// OR use an id for a room?
		std::vector<Room> rooms_{};

	public:

		// TODO
		void startAcceptingConnections() {

		}

		// TODO
		// callback
		void onAcceptedConnection() {
			if (rooms_.empty()) {

			}

			// Create a room and a session
		}

		// TODO


	private:

	};

}
