#pragma once

#include <queue>
#include <vector>

#include <boost/asio.hpp>

#include "chat/message.hpp"

// A Session is the server-side object for one connected client.
// It is created when the server accepts a connection, and destroyed on EOF or error.
//
// It owns:
//   - the socket: an Asio object that holds the connection's file descriptor.
//                 Every read and write is a system call that passes that descriptor to the kernel.
//   - a read buffer:  our memory. read() drains bytes from the kernel RECEIVE buffer into it.
//   - a write queue:  our memory. Outgoing Messages, in order.
//                     We start one write at a time: the next write starts when the previous one completes.
//                     If two writes ran at once, their bytes could mix in the kernel SEND buffer.
//                     A write completes once its bytes are copied into the kernel SEND buffer.
//
// Each Session knows its Room, so it can hand every Message it reads to that Room.

// *** Caveat with blocking writes ***
// Imagine a Server sending a Message to Client B
// Recall that the Kernel's SEND buffer can only read sequentially and will only remove bytes that are ACK by the destination
// IF Client B becomes busy or its network is slow, it fails to drain data from its Kernels RECEIVE buffer
// Its kernel tells our server that is has 'no more room' to receive new data.
// Now the Server's kernel SEND buffer starts growing and it fills up. A new write request from the server is received
// The write call blocks until the SEND buffer free's up, meaning if there were other clients that needed to receive
// this message they would have to wait even if their connections or programs were able to receive new data.

namespace chat {

	class Session {
		// Note that when a client requests a connection, our server accepts it and THE KERNEL creates a new socket for it.
		// This socket is connected and the client's IP and port are ALREADY set. Now the server will be able to send data
		// to the client by using this socket object.
		boost::asio::ip::tcp::socket socket_;
		std::vector<uint8_t> readBuffer_;
		std::queue<Message> writeQueue_;

		// Called when data is put on the Kernel's SEND buffer (we can now try to send)
		// This will start a chain (recursive almost)
		const std::function<void()> onNextWrite_ = [&writeQueue_] () {
			if (writeQueue_.empty()) {
				return;
			}
			sendMessage(std::move(writeQueue_.pop()));
		};

	public:

		// TODO for server origin messages, ensure we leverage rvalue reference types
		void sendMessage(Message&& message) {
			std::uint8_t messageSize = message.getHeader().bodyLength;
			std::uint8_t* data = message.getBodyByteData();
			this->socket_.async_write_some(boost::asio::buffer(data, messageSize), this->onNextWrite_);
		}
	};

}
