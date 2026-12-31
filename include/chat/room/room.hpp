#pragma once

#include <memory>
#include <unordered_map>
#include <boost/uuid/uuid.hpp>
#include "../util/uuid.hpp"
#include "../include/chat/message/message.hpp"

namespace chat::session {
	class ClientSession;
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

		// Notify all clients of message originating from given Client
		void notifyAll(const message::AnyMessage& message, boost::uuids::uuid originClientSessionId);

		// Notify all Clients in the room
		void notifyAll(const message::AnyMessage& message);

		// Add a Session when a Client requests to connect to a Room
		void addClientSession(std::shared_ptr<session::ClientSession> clientSession);

		// Remove a Session when a Client's connections drops, or they leave the room
		void removeClientSession(boost::uuids::uuid clientSessionId);
	};
}
