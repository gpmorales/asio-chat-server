#pragma once
#include "chat/session.hpp"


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
		const std::vector<Session> liveClientSessions_{};

	public:

		// Add logic to have Server fan out messages to all of its clients with active Sessions TODO
		void fanOutMessage(Message&& message) {
			for (const Session& clientSession : this->liveClientSessions_) {
				clientSession.sendMessage(message);
			}
		}

		// Add a Session when a client requests to connect to a Room TODO
		// Remove a Session when a client's connections drops or they leave the room TODO

	};




}