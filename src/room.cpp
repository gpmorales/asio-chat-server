#include "chat/room.hpp"
#include "chat/client_session.hpp"
#include "chat/util/byte_buffer.hpp"

namespace chat {

	void Room::sendMessageToAllClients(std::optional<boost::uuids::uuid> originatingSessionId , const Message& message) {
		// Makes a single shared ptr for the message byte buffer so all Sessions hold references to the SAME queue of byte buffers

		// Note that by passing the shared message buffer by value, the reference count gets incremented by 1 for each
		// receiving client session (the originating session is skipped), which leaves us with 1 + # of receiving sessions for the counter

		// buildMessageByteBuffer returns a temp (prvalue), so make_shared() uses transfers ownership of the vector handle via move ctor
		std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer =
				std::make_shared<const std::vector<uint8_t>>(util::buildMessageByteBuffer(message));

		for (const auto &[_, clientSession]: clientSessionsById_) {
			// skip the originating session id to prevent sending the message back to the client
			if (!originatingSessionId.has_value() || originatingSessionId.value() != clientSession->getClientSessionId()) {
				clientSession->sendMessage(sharedMessageBuffer);
			}
		}
	}

	void Room::addClientSession(std::shared_ptr<ClientSession> clientSession) {
		// Pass by value increments the reference counter by 1 and std::move ensures we don't
		// decrement the control block's reference counter when the handle is destroyed at the scope exit
		const boost::uuids::uuid clientSessionId = clientSession->getClientSessionId();
		if (!clientSessionsById_.contains(clientSessionId)) {
			clientSessionsById_[clientSessionId] = std::move(clientSession);
			clientSessionsById_[clientSessionId].get()->startReadingMessages();
		}
	}

	void Room::removeClientSession(const boost::uuids::uuid clientSessionId) {
		// Destroys the shared_ptr handle in the map, decrementing the control block's reference counter by 1
		// if this is the only reference, it will destroy the session itself as well
		auto shared_ptr = clientSessionsById_.at(clientSessionId);
		clientSessionsById_.erase(clientSessionId);
	}

}
