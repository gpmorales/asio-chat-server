#include "chat/client_session.hpp"
#include <iostream>
#include <boost/uuid/uuid_io.hpp>
#include "chat/room.hpp"

namespace chat {

	ClientSession::ClientSession(boost::asio::ip::tcp::socket &&socket, Room &room) : socket_(std::move(socket)), room_(room) {}

	// ============================ Public methods ============================
	void ClientSession::sendMessage(std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer) {
		// Transfer ownership of the shared_ptr container to the 'sendQueue' to prevent a reference count decrement at scope exit
		sendQueue_.push(std::move(sharedMessageBuffer));
		if (sendQueue_.size() == 1) {
			sendNextMessage();
		}
	}

	void ClientSession::startReadingMessages() {
		// TODO readClientIdentityMessage() first
		readNextMessageHeader();
	}

	boost::uuids::uuid ClientSession::getClientSessionId() const {
		return id_;
	}

	// ========================================================================


	// ============================ Private methods ============================
	void ClientSession::sendNextMessage() {
		// The byte buffer is populated with the entire Message -> [messageHeader..., messageBody]
		// This is a reference to the queue element, it will survive the scope of this function (only the address  var is destroyed)
		const std::vector<uint8_t> *messageByteBuffer = sendQueue_.front().get();

		// This callback is invoked when ALL bytes are successfully written to the SEND buffer (no partial writes)
		// Can also be invoked when the client disconnects, returning an error code that we must handle.
		boost::asio::async_write(
			socket_,
			boost::asio::buffer(messageByteBuffer->data(), messageByteBuffer->size()),
			[sharedConnectionSession = shared_from_this()](const boost::system::error_code &errorCode, const size_t bytesWritten) {
				// Keep connection session object alive while writing to SEND buffer by sharing another reference to this session
				if (errorCode.failed()) {
					sharedConnectionSession->terminateSession(errorCode);
					return;
				}

				std::clog << "Session " << sharedConnectionSession->id_ << ": wrote " << bytesWritten << " bytes\n";

				// Remove the front message from the queue since by this point we have completed writing all bytes to the SEND buffer
				sharedConnectionSession->sendQueue_.pop();

				// Assuming this method is invoked at most once at any given moment, we can start trying to write the next
				// message on the queue to the SEND buffer. sendNextMessage() will use this method as its recursive callback.
				if (!sharedConnectionSession->sendQueue_.empty()) {
					sharedConnectionSession->sendNextMessage();
				}
			}
		);
	}

	//void ClientSession::readIdentityMessage() {
	//	const std::shared_ptr<ClientSession> sharedConnectionSession = shared_from_this();
	//	boost::asio::async_read(
	//		socket_,
	//		boost::asio::buffer(, ),
	//		[sharedConnectionSession](const boost::system::error_code &errorCode, const size_t bytesRead) {
	//			if (errorCode.failed()) {
	//				sharedConnectionSession->terminateSession(errorCode);
	//				return;
	//			}

	//			std::clog << "Session " << sharedConnectionSession->id_ << ": read body, " << bytesRead << " bytes\n";
	//			sharedConnectionSession->startReadingMessages();
	//		}
	//	);
	//}

	void ClientSession::readNextMessageHeader() {
		// Keep connection session object alive while reading from RECEIVE buffer
		boost::asio::async_read(
			socket_,
			boost::asio::buffer(&receivedMessageHeader_, sizeof(Message::Header)),
			[sharedConnectionSession = shared_from_this()
			](const boost::system::error_code &errorCode, const size_t bytesRead) {
				if (errorCode.failed()) {
					sharedConnectionSession->terminateSession(errorCode);
					return;
				}

				std::clog << "Session " << sharedConnectionSession->id_ << ": read header, " << bytesRead
						<< " bytes, bodyLength " << sharedConnectionSession->receivedMessageHeader_.bodyLength << '\n';

				// Validate header
				if (sharedConnectionSession->receivedMessageHeader_.magicNumber != Message::Header::MAGIC_NUMBER) {
					sharedConnectionSession->terminateSession(
						boost::system::errc::make_error_code(boost::system::errc::protocol_error));
					return;
				}

				// Try to read the message body assuming the message header was properly parsed
				sharedConnectionSession->readMessageBody();
			}
		);
	}

	void ClientSession::readMessageBody() {
		// Resize singleton buffer (will reallocate new heap storage and default initialize, so std::move is a safe op)
		receivedMessageBody_.resize(receivedMessageHeader_.bodyLength);

		boost::asio::async_read(
			socket_,
			boost::asio::buffer(receivedMessageBody_.data(), receivedMessageBody_.size()),
			[sharedConnectionSession = shared_from_this()
			](const boost::system::error_code &errorCode, const size_t bytesRead) {
				if (errorCode.failed()) {
					sharedConnectionSession->terminateSession(errorCode);
					return;
				}

				const std::string text = std::string(sharedConnectionSession->receivedMessageBody_.begin(),
				                                     sharedConnectionSession->receivedMessageBody_.end());

				std::clog << "Session " << sharedConnectionSession->id_ << ": read body, " << bytesRead << " bytes ==> " << text
						<< "\n";


				// Create Message and notify room
				const boost::uuids::uuid originatingSessionId = sharedConnectionSession->id_;
				Message message = Message{
					sharedConnectionSession->receivedMessageHeader_,
					std::move(sharedConnectionSession->receivedMessageBody_)
				};

				sharedConnectionSession->room_.sendMessageToAllClients(
					originatingSessionId,
					message
				);

				// Begin reading the next header (asynchronously) on successful read of this entire Message
				sharedConnectionSession->readNextMessageHeader();
			}
		);
	}

	void ClientSession::terminateSession(const boost::system::error_code &error_code) {
		if (closed_) {
			return;
		}
		closed_ = true;

		std::cerr << "Session terminated: " << error_code.message() << '\n';

		boost::system::error_code closeError;
		socket_.close(closeError);

		if (closeError) {
			std::cerr << "Socket close failed: " << closeError.message() << '\n';
		}

		room_.removeClientSession(id_);
	}

	// ========================================================================
}
