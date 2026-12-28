#pragma once

#include <iostream>
#include <queue>
#include <unordered_set>
#include <vector>
#include <boost/asio/ip/tcp.hpp>
#include <boost/uuid/uuid.hpp>

#include "session_interface.hpp"
#include "../message/message.hpp"
#include "chat/message/message_header.hpp"
#include "chat/room/room.hpp"
#include "chat/util/uuid.hpp"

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

// *** Why a Session is held by a shared_ptr ***
// An async read or write returns at once. Its callback runs LATER, on the event-loop thread.
// The Room or the client can drop the Session (destroy it) before that callback runs.
// Without protection, the callback then uses a Session that is already freed. That is a crash.
//
// Fix: each async call captures a copy of the shared_ptr ('self', from shared_from_this()) in its callback.
// That copy keeps the Session alive by incrementing the reference counter until the callback runs.
// The callback sees the error, starts no new read or write, and returns.
// Then the last shared_ptr goes away, and only then is the Session destroyed.


// ================ Kernel SEND buffer caveats ================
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
//
// Solution:
// Only call the non_blocking write() if the queue has one item. All messages are queued up
// but this guarantees the SINGLE-WRITE-AT-A-TIME rule. Once the message's bytes have been put on the SEND buffer
// the callback is invoked, we remove the message from the top of the queue since we finished processing it
// we then check if there are more messages on the queue, and start processing the next only. This ensures
// that 'writeToSocket_' is only called once at any given moment while there are multiple messages.


// ============== Kernel RECEIVE buffer facts ==============
// 1) The RECEIVE buffer is a stream of BYTES, just like the send buffer. It has no message boundaries.
//    TCP keeps each client's bytes in order, so we never reorder them ourselves.
//
// 2) Only one read at a time per socket. Bytes that arrive between our reads wait in the
//    kernel receive buffer until we ask for them, so we need no queue of our own here.
//
// 3) The read must be non-blocking. A blocking read freezes the server's thread while this client
//    sends nothing, so every other Session on that thread waits too.
//    Reading promptly also keeps the RECEIVE buffer from filling. A full receive buffer makes our
//    kernel report "no room" (window = 0), and then the client's kernel stops sending.

namespace chat::session {
	using AnyMessage = std::variant<message::JoinMessage, message::ChatMessage, message::LeaveMessage,
		message::ReadyMessage,
		message::IdentityMessage>;

	// 2-Way bridge (via TCP socket) between Client and Server

	class ClientSession : public SessionInterface, public std::enable_shared_from_this<ClientSession> {
		// Unique connection session identifier
		boost::uuids::uuid id_ = util::generateUuid();

		// Client requests a connection, our io_context accepts the connection and creates a Socket object
		// The server creates a Session obj for 2-way communication between the Client and Server by accepting the object here
		boost::asio::ip::tcp::socket socket_;

		// Used to capture Client-side data
		message::Header receivedMessageHeader_{};
		std::vector<uint8_t> receivedMessageBody_{};

		// Meant to send Server-side data to the client
		std::queue<std::shared_ptr<const std::vector<uint8_t>> > sendQueue_{};

		// The Room that owns this Session's. Each Session belongs to only one Room (for now).
		// Relays client-sent data to other clients in the same room
		// TODO should reference all rooms client has joined
		Room &room_;

		bool hasClosed_ = false;

		bool hasClientIdentified_ = false;

	public:
		ClientSession(boost::asio::ip::tcp::socket &&socket, Room &room) : socket_(std::move(socket)), room_(room) {
		}

		void sendMessage(std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer) override {
			// Transfer ownership of the shared_ptr container to the 'sendQueue' to prevent a reference count decrement at scope exit
			sendQueue_.push(std::move(sharedMessageBuffer));
			if (sendQueue_.size() == 1) {
				sendNextMessage();
			}
		}

		void awaitIdentification() override {
			boost::asio::async_read(
				socket_,
				boost::asio::buffer(&receivedMessageHeader_, sizeof(message::Header)),
				[sharedClientSession = shared_from_this()](const boost::system::error_code &errorCode, const size_t bytesRead) {
					if (errorCode) {
						sharedClientSession->terminateSession(errorCode);
						return;
					}

					const message::Header &messageHeader = sharedClientSession->receivedMessageHeader_;

					if (messageHeader.magicNumber != message::Header::MAGIC_NUMBER) {
						sharedClientSession->terminateSession(
							boost::system::errc::make_error_code(boost::system::errc::protocol_error),
							"message header had invalid magic number"
						);
						return;
					}

					if (messageHeader.messageType != message::MessageType::IDENTITY) {
						sharedClientSession->terminateSession(
							boost::system::errc::make_error_code(boost::system::errc::protocol_error),
							"expected MessageType of 'IDENTIFY' when awaiting Client identification"
						);
						return;
					}

					std::cout << "Client self-identification started...\n";
					sharedClientSession->readNextMessage(message::MessageType::IDENTITY, messageHeader.messageLength_);
				}
			);
		}

		boost::uuids::uuid getClientSessionId() const override {
			return id_;
		}

	private:
		/*
		 * This callback is invoked when exactly the number of bytes we asked for are written in our Message Header 'buffer'
		 * or there is an error when populating this buffer.
		 */
		void readNextMessageHeader() {
			if (!hasClientIdentified_) {
				terminateSession(
					boost::system::errc::make_error_code(boost::system::errc::protocol_error),
					"can not listen for messages when Client has not identified themselves"
				);
				return;
			}

			// Keep connection session object alive while reading from RECEIVE buffer
			boost::asio::async_read(
				socket_,
				boost::asio::buffer(&receivedMessageHeader_, sizeof(message::Header)),
				[sharedClientSession = shared_from_this()](const boost::system::error_code &errorCode, const size_t bytesRead) {
					if (errorCode) {
						sharedClientSession->terminateSession(errorCode);
						return;
					}

					const message::Header &messageHeader = sharedClientSession->receivedMessageHeader_;

					if (messageHeader.magicNumber != message::Header::MAGIC_NUMBER) {
						sharedClientSession->terminateSession(
							boost::system::errc::make_error_code(boost::system::errc::protocol_error),
							"message header had invalid magic number"
						);
						return;
					}

					sharedClientSession->readNextMessage(messageHeader.messageType, messageHeader.messageLength_);
				}
			);
		}

		void readNextMessage(message::MessageType messageType, const size_t messageLength) {
			receivedMessageBody_.resize(messageLength);

			boost::asio::async_read(
				socket_,
				boost::asio::mutable_buffer(receivedMessageBody_.data(), receivedMessageBody_.size()),
				[sharedClientSession = shared_from_this(), messageType](const boost::system::error_code &errorCode,
				                                                        const size_t bytesRead) {
					if (errorCode.failed()) {
						sharedClientSession->terminateSession(errorCode);
						return;
					}
					const boost::uuids::uuid originatingClientSessionId = sharedClientSession->id_;
					const std::vector<uint8_t> &messageBytes = sharedClientSession->receivedMessageBody_;

					// Parse message and notify Room
					std::optional<AnyMessage> clientMessage = parseClientMessage(messageType, messageBytes);
					if (!clientMessage.has_value()) {
						sharedClientSession->terminateSession(
							errorCode,
							"failed to parse Client message body of type '" + message::toName(messageType) + "'"
						);
					}

					switch (messageType) {
						case message::MessageType::JOIN:
							sharedClientSession->room_.notifyAll(clientMessage.value(), originatingClientSessionId);
							sharedClientSession->room_.addClientSession(sharedClientSession);
							break;
						case message::MessageType::LEAVE:
							sharedClientSession->room_.notifyAll(clientMessage.value(), originatingClientSessionId);
							sharedClientSession->room_.removeClientSession(originatingClientSessionId);
							break;
						case message::MessageType::CHAT_SEND:
							sharedClientSession->room_.notifyAll(clientMessage.value(), originatingClientSessionId);
							break;
						case message::MessageType::IDENTITY:
							sharedClientSession->hasClientIdentified_ = true;
							break;
						default:
							std::cerr << "Received unexpected Client message body of type '" << message::toName(messageType) << "'\n";
					}

					// Begin reading the next header on successful read of this entire Message envelope from the Client
					sharedClientSession->readNextMessageHeader();
				}
			);
		}

		/*
			This callback is invoked when ALL bytes are successfully written to the SEND buffer (no partial writes)
			Can also be invoked when the client disconnects, returning an error code that we must handle.
		 */
		void sendNextMessage() {
			// The byte buffer is populated with the entire Message -> [messageHeader..., messageBody]
			// This is a reference to the queue element, it will survive the scope of this function (only the address container is destroyed)
			const std::vector<uint8_t> &messageByteBuffer = *sendQueue_.front();

			// This callback is invoked when ALL bytes are successfully written to the SEND buffer (no partial writes)
			// Can also be invoked when the client disconnects, returning an error code that we must handle.
			boost::asio::async_write(
				socket_,
				boost::asio::buffer(messageByteBuffer.data(), messageByteBuffer.size()),
				[sharedClientSession = shared_from_this()] (const boost::system::error_code &errorCode, const size_t bytesWritten) {
					// Keep connection session object alive while writing to SEND buffer by sharing another reference to this session
					if (errorCode) {
						sharedClientSession->terminateSession(errorCode);
						return;
					}

					// Remove the front message from the queue since by this point we have completed writing all bytes to the SEND buffer
					sharedClientSession->sendQueue_.pop();

					// Assuming this method is invoked at most once at any given moment, we can start trying to write the next
					// message on the queue to the SEND buffer. sendNextMessage() will use this method as its recursive callback.
					if (!sharedClientSession->sendQueue_.empty()) {
						sharedClientSession->sendNextMessage();
					}
				}
			);
		}

		/*
		 * Closes the socket object and notify owning Room to drop this connection.
		 * If the owning room removes the last reference to this Session, the Session's destructor is invoked
		 */
		void terminateSession(const boost::system::error_code &error_code, const std::string &reason = "") {
			if (hasClosed_) {
				return;
			}
			hasClosed_ = true;

			std::cerr << "Session terminated with error message '" << error_code.message() << "'";
			if (!reason.empty()) {
				std::cerr << " because " << reason << '\n';
			}

			boost::system::error_code closeError;
			socket_.close(closeError);
			if (closeError) {
				std::cerr << "Socket close failed: " << closeError.message() << '\n';
			}

			room_.removeClientSession(id_);
		}

		static std::optional<AnyMessage> parseClientMessage(message::MessageType messageType,
		                                                    const std::vector<uint8_t> &bytes) {
			switch (messageType) {
				case message::MessageType::IDENTITY:
					return message::IdentityMessage::parseFrom(bytes);
				case message::MessageType::JOIN:
					return message::JoinMessage::parseFrom(bytes);
				case message::MessageType::LEAVE:
					return message::LeaveMessage::parseFrom(bytes);
				case message::MessageType::CHAT_SEND:
					return message::ChatMessage::parseFrom(bytes);
				default:
					return std::nullopt;
			};
		}
	};
}
