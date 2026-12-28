#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <variant>
#include <boost/uuid/uuid.hpp>
#include "../util/uuid.hpp"
#include "chat/message/message.hpp"

namespace chat::session {
	class ClientSession;
	using AnyMessage =
	std::variant<message::JoinMessage, message::ChatMessage, message::LeaveMessage, message::ReadyMessage,
		message::IdentityMessage>;
}

// A Room is a server-side group of active Sessions (one Session = one connected client).
//
// Its job is to route messages:
//   - join:    add a Session to the room.
//   - leave:   remove a Session from the room (on disconnect or error).
//   - deliver: give one Message to every other Session in the room.
//
// A Room is never sent over TCP. Clients only know its ID, which travels in Message::Header::roomId.
//
// The link goes both ways: the Room knows its Sessions, and each Session knows its Room,
// so a Session can hand each Message it reads to the correct Room.
namespace chat {

	// Server-side object
	class Room {
		boost::uuids::uuid id_ = util::generateUuid();
		std::unordered_map<boost::uuids::uuid, std::shared_ptr<session::ClientSession>> clientSessionsById_{};

	public:

		void notifyAll(const session::AnyMessage& message, std::optional<boost::uuids::uuid> originatingSessionId);

		// Add a Session when a client requests to connect to a Room
		void addClientSession(std::shared_ptr<session::ClientSession> clientSession);

		// Remove a Session when a client's connections drops, or they leave the room
		void removeClientSession(boost::uuids::uuid clientSessionId);
	};
}
