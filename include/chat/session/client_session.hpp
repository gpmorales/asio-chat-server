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
#include "chat/util/byte_buffer.hpp"
#include "chat/util/uuid.hpp"


/**
 * 2-Way bridge (via TCP socket) between Client and Server
 */
namespace chat::session {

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

		boost::uuids::uuid clientToken_{};

		bool hasClientIdentified_ = false;

	public:

		ClientSession(boost::asio::ip::tcp::socket &&socket, Room &room) : socket_(std::move(socket)), room_(room) {}

		void startReceivingMessages() override {
			std::cout << "Waiting for Client identification handshake...\n";
			receiveMessageHeader(true);
		}

		void sendMessage(std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer) override {
			// Transfer ownership of the shared_ptr container to the 'sendQueue' to prevent a reference count decrement at scope exit
			if (!hasClientIdentified_) {
				terminateSession(
					boost::system::errc::make_error_code(boost::system::errc::protocol_error),
					"client identification handshake has not been completed, rejecting request to send message"
				);
			}

			sendQueue_.push(std::move(sharedMessageBuffer));

			// Enforce ONE-WRITE-AT-A-TIME policy by only processing the queue with single element
			if (sendQueue_.size() == 1) {
				sendNextMessage();
			}
		}

		boost::uuids::uuid getClientSessionId() const override {
			return id_;
		}

	private:

		/**
		 * This callback is invoked when exactly the number of bytes we asked for are written in our Message Header 'buffer'
		 * or there is an error when populating this buffer.
		 *
		 * @param isInitialIdentification
		 */
		void receiveMessageHeader(bool isInitialIdentification) {
			if (!isInitialIdentification && !hasClientIdentified_) {
				terminateSession(
					boost::system::errc::make_error_code(boost::system::errc::protocol_error),
					"client identification handshake has not been completed, rejecting request to wait for new messages"
				);
				return;
			}

			// Keep connection session object alive while reading from RECEIVE buffer
			boost::asio::async_read(
				socket_,
				boost::asio::buffer(&receivedMessageHeader_, sizeof(message::Header)),
				[sharedClientSession = shared_from_this(), isInitialIdentification] (const boost::system::error_code &errorCode, const size_t bytesRead) {
					try {
						if (hasIoError(errorCode)) {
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

						if (isInitialIdentification && messageHeader.messageType != message::MessageType::IDENTITY) {
							sharedClientSession->terminateSession(
								boost::system::errc::make_error_code(boost::system::errc::protocol_error),
								"expected MessageType of 'IDENTIFY' for initial client handshake"
							);
							return;
						}

						sharedClientSession->receiveMessageBody(messageHeader.messageType, messageHeader.messageLength);

					} catch (const std::exception& ex) {
						sharedClientSession->terminateSession(errorCode, ex.what());
					}
				}
			);
		}

		/**
		 * Invoked after a valid Message header has been parsed. Expects a specific type of message body of the given length
		 * in bytes.
		 * @param messageType
		 * @param messageLength
		 */
		void receiveMessageBody(const message::MessageType messageType, const size_t messageLength) {
			if (messageLength > message::MAX_MESSAGE_BODY_SIZE) {
				terminateSession(
					boost::system::errc::make_error_code(boost::system::errc::bad_message),
					"refusing to parse Client message, exceeds maximum size: " + messageLength
				);
				return;
			}

			receivedMessageBody_.resize(messageLength);

			boost::asio::async_read(
				socket_,
				boost::asio::mutable_buffer(receivedMessageBody_.data(), receivedMessageBody_.size()),
				[sharedClientSession = shared_from_this(), messageType] (const boost::system::error_code &errorCode, const size_t bytesRead) {
					try {
						if (hasIoError(errorCode)) {
							sharedClientSession->terminateSession(errorCode);
							return;
						}
						sharedClientSession->processMessageBody(messageType);

						// Begin reading the next header on successful read of Message body from the Client
						sharedClientSession->receiveMessageHeader(false);

					} catch (const std::exception &ex) {
						sharedClientSession->terminateSession(errorCode, ex.what());
					}
				}
			);
		}

		void processMessageBody(const message::MessageType messageType) {
			const boost::uuids::uuid originatingClientSessionId = getClientSessionId();
			const std::vector<uint8_t>& receivedMessageBytes = receivedMessageBody_;

			// Parse message and notify Room
			std::optional<message::AnyMessage> clientMessage = parseMessage(receivedMessageBytes, messageType);
			if (!clientMessage.has_value()) {
				terminateSession(
					boost::system::errc::make_error_code(boost::system::errc::bad_message),
					"failed to parse Client message body of type '" + message::toName(messageType) + "'"
				);
				return;
			}

			switch (messageType) {
				case message::MessageType::JOIN:
					room_.notifyAll(clientMessage.value(), originatingClientSessionId);
					room_.addClientSession(shared_from_this());
					break;
				case message::MessageType::LEAVE:
					room_.notifyAll(clientMessage.value(), originatingClientSessionId);
					room_.removeClientSession(originatingClientSessionId);
					break;
				case message::MessageType::CHAT_SEND:
					room_.notifyAll(clientMessage.value(), originatingClientSessionId);
					break;
				case message::MessageType::IDENTITY:
					if (hasClientIdentified_) {
						terminateSession(
							boost::system::errc::make_error_code(boost::system::errc::protocol_error),
							"client has already completed identity handshake, rejecting session"
						);
					}
					if (auto *identityMessage = std::get_if<message::IdentityMessage>(&clientMessage.value())) {
						clientToken_ = identityMessage->getClientToken();
						hasClientIdentified_ = true;
						acknowledgeIdentityHandshake();
					} else {
						terminateSession(
							boost::system::errc::make_error_code(boost::system::errc::bad_message),
							"client identification request did not include auth token, rejecting session"
						);
					}
					break;
				default:
					std::cerr << "Received unexpected Client message type '" << message::toName(messageType) << "'\n";
			}
		}

		/*
			This callback is invoked when ALL bytes are successfully written to the SEND buffer (no partial writes)
			Can also be invoked when the client disconnects, returning an error code that we must handle.
		 */
		void sendNextMessage() {
			const std::vector<uint8_t> &messageByteBuffer = *sendQueue_.front();
			boost::asio::async_write(
				socket_,
				boost::asio::buffer(messageByteBuffer.data(), messageByteBuffer.size()),
				[sharedClientSession = shared_from_this()] (const boost::system::error_code &errorCode, const size_t bytesWritten) {
					try {
						// Keep connection session object alive while writing to SEND buffer by sharing another reference to this session
						if (hasIoError(errorCode)) {
							return;
						}

						// Remove the front message from the queue since by this point we have completed writing all bytes to the SEND buffer
						sharedClientSession->sendQueue_.pop();

						// Assuming this method is invoked at most once at any given moment, we can start trying to write the next
						// message on the queue to the SEND buffer. sendNextMessage() will use this method as its recursive callback.
						if (!sharedClientSession->sendQueue_.empty()) {
							sharedClientSession->sendNextMessage();
						}

					} catch (const std::exception& ex) {
						sharedClientSession->terminateSession(errorCode, ex.what());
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

			std::cerr << "Session terminated with message: '" << error_code.message() << "'";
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

		void acknowledgeIdentityHandshake() {
			std::shared_ptr<const std::vector<uint8_t>> readyMessage =
				std::make_shared<const std::vector<uint8_t>>(util::buildServerMessageByteBuffer(message::ReadyMessage{}));
			sendMessage(readyMessage);
		}

		static bool hasIoError(const boost::system::error_code& errorCode) {
			if (errorCode == boost::asio::error::eof) {
				std::cout << "Client closed the connection\n";
				return true;
			} if (errorCode == boost::asio::error::operation_aborted) {
				return false;
			} if (errorCode) {
				return true;
			}
			return false;
		}
	};
}
