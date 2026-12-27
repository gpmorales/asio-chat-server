#include <boost/asio.hpp>

#include "chat/server.hpp"

int main() {
	// main owns the event loop. It must outlive the Server, which holds a reference to it.
	boost::asio::io_context ioContext;

	chat::Server server(ioContext);
	server.acceptClientSessions();

	// Blocks and runs every callback until no async operation is left
	ioContext.run();
}
