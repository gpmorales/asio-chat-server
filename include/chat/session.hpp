#pragma once

#include <queue>
#include <vector>
#include <boost/asio.hpp>
#include "chat/message.hpp"
#include <cstring>

#include "room.hpp"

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

	class Session : public std::enable_shared_from_this<Session> {


		// NOTE: When a client requests a connection, our server accepts it and THE KERNEL creates a new socket for it.
		// This socket is connected and the client's IP and port are ALREADY set on it. Now the server will be able to send data
		// to the client by using this socket object.
		boost::uuids::uuid id_;
		boost::asio::ip::tcp::socket socket_;
		std::vector<uint8_t> readBuffer_;
		std::queue<std::vector<uint8_t>> writeQueue_;
		std::unique_ptr<Room> room;

		// Called when data is put on the Kernel's SEND buffer (the kernel will handle sending the data to its destination)
		// This will start a chain (recursive almost)

		// *** Kernel SEND buffer caveats ***
		// 1) Each socket gets its OWN send buffer and receive buffer in kernel memory. There is no global one.
		//    The ONE-WRITE-AT-A-TIME rule (point 4) applies per socket. Different sockets never mix bytes.
		//
		// 2) The send buffer is a queue of BYTES, not of messages, and it has a size limit.
		//    Each write adds its bytes to the end, in order. The kernel does not know where one Message ends and the next one starts.
		//    The kernel takes bytes from the front and sends them. Sent bytes stay until the other side ACKs them,
		//    then the kernel removes them. With no ACK in time, the kernel sends the same bytes again.
		//
		// 3) When the send buffer is full:
		//    - blocking write:     the thread waits until there is room.
		//    - non-blocking write: the kernel takes only the bytes that fit (maybe none) and returns how many.
		//                          This is not an error. The rest must go in another system call.
		//
		// 4) So one Message can take several system calls. If a second write on the SAME socket starts
		//    before the first one finishes, their bytes interleave, and both Messages are corrupted.

		// Solution:
		// Only call the non_blocking write() if the queue has one item. All messages are queued up
		// but this guarantees the SINGLE-WRITE-AT-A-TIME rule. Once the message's bytes have been put on the SEND buffer
		// the callback is invoked, we remove the message from the top of the queue since we finished processing it
		// we then check if there are more messages on the queue, and start processing the next only. This ensures
		// that 'writeToSocket_' is only called once at any given moment while there are multiple messages.
		void onCompletedWrite_(const boost::system::error_code &errorCode) {
			if (errorCode) {
				// stop the chain and close the session
				socket_.close();
				room->notifySessionTermination();
				return;
			}

			// Assume we have completed writing all bytes of the previous message to the SEND buffer stream
			writeQueue_.pop();

			// Get the next message at top of the queue via peak, then send it, that way the next callback
			// will only be invoked when all of its bytes are written to the SEND buffer
			if (!writeQueue_.empty()) {
				processNextMessage_();
			}
		}

		void processNextMessage_() {
			// The byte buffer is populated with the entire Message -> [messageHeader..., messageBody]
			// This is a reference to the queue element, it will survive the scope of this function (only the address container is destroyed)
			const std::vector<uint8_t>& messageByteBuffer = writeQueue_.front();

			// shared pointer is copied since it's passed by value, incrementing counter
			const std::shared_ptr<Session> sharedConnectionSession = shared_from_this();
			boost::asio::async_write(
				socket_,
				boost::asio::buffer(messageByteBuffer,  messageByteBuffer.size()),
				[sharedConnectionSession] (const boost::system::error_code &errorCode, size_t _) {
					sharedConnectionSession->onCompletedWrite_(errorCode);
					if (errorCode) {
						sharedConnectionSession.reset();
					}
				}
			);
		}

		// This callback is called once ALL bytes of data are placed on the SEND buffer,which means there was no
		// partial write. However, it is also called when the client disconnects, returning an error that we must handle.

		// ========================== Helper methods ==========================
		static std::vector<uint8_t> buildMessageByteBuffer_(const Message& message) {
			std::vector<uint8_t> byteBuffer;
			byteBuffer.resize(message.getTotalSize());

			const Message::Header messageHeader = message.getHeader();

			std::memcpy(byteBuffer.data(), &messageHeader, sizeof(Message::Header));
			std::memcpy(byteBuffer.data() + sizeof(Message::Header), message.getBodyByteData(), message.getBodySize());
			return byteBuffer;
		}


	public:
		// TODO default ctor, delete no arg ctor

		void sendMessage(const Message& message) {
			std::vector<uint8_t> messageByteBuffer = buildMessageByteBuffer_(message);
			writeQueue_.push(std::move(messageByteBuffer));
			if (writeQueue_.size() == 1) {
				processNextMessage_();
			}
		}

		boost::uuids::uuid getSessionId() const {
			return id_;
		}

	};
}
