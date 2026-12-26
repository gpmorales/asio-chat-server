#pragma once

#include <ranges>
#include "chat/session.hpp"
#include <unordered_map>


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
		boost::uuids::uuid id_{};
		std::unordered_map<boost::uuids::uuid, std::shared_ptr<Session> > clientSessionsById_{};

	public:
		// Add logic to have Server fan out messages to all of its clients with active Sessions TODO
		void fanOutMessage(const Message &message) {
			for (const std::shared_ptr<Session> &clientSession: clientSessionsById_ | std::views::values) {
				clientSession->sendMessage(message);
			}
		}

		// Add a Session when a client requests to connect to a Room TODO
		void addClientSession(std::shared_ptr<Session> clientSession) {
			if (!clientSessionsById_.contains(clientSession->getSessionId())) {
				clientSessionsById_[clientSession->getSessionId()] = std::move(clientSession);
			}
		}

		// Remove a Session when a client's connections drops or they leave the room TODO
		void removeSession(boost::uuids::uuid clientSessionId) {
			clientSessionsById_.erase(clientSessionId);
		}
	};
}
