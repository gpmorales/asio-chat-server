#pragma once

#include <ranges>
#include "chat/session.hpp"
#include <unordered_map>
#include "util/byte_buffer.hpp"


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
		std::unordered_map<boost::uuids::uuid, std::shared_ptr<Session>> clientSessionsById_{};

	public:
		// Add logic to have Server fan out messages to all of its clients with active Sessions TODO
		void fanOutMessage(const Message& message) {
			// Make a single shared ptr for the message buffer so all Sessions point to the same bytes of data
			// We only need read access from the message so we can leverage a const lvalue reference type
			// Note that by passing the shared message buffer by value, the reference count for this handle here
			// gets incremented by 1 for each client session, which leaves us with 1 + # of sessions for the counter
			// We then exit, and this shared_ptr object (a small obj on the stack with 2 pointers, one to the vector
			// and another to the control block with the counter, both on the heap) is destroyed, decrementing the global
			// counter by 1

			// make_shared will allocated space in the heap, then buildMessageByteBuffer returns a temp vector (prvalue)
			// so the make_shared() invokes the move ctor and transfers ownership of the vector handle
			std::shared_ptr<const std::vector<uint8_t>> sharedMessageBuffer =
					std::make_shared<const std::vector<uint8_t>>(util::buildMessageByteBuffer(message));

			for (const auto &[_, clientSession]: clientSessionsById_) {
				clientSession->sendMessage(sharedMessageBuffer);
			}
		}

		// Add a Session when a client requests to connect to a Room
		void addClientSession(std::shared_ptr<Session> clientSession) {
			// Pass by value increments the reference counter by 1 and std::move ensures we don't
			// increment the control block's reference counter when placing the shared_ptr handle in the map
			if (!clientSessionsById_.contains(clientSession->getSessionId())) {
				clientSessionsById_[clientSession->getSessionId()] = std::move(clientSession);
			}
		}

		// Remove a Session when a client's connections drops or they leave the room TODO
		void removeSession(const boost::uuids::uuid clientSessionId) {
			// Destroys the shared_ptr handle in the map, decrementing the control block's reference counter by 1
			// if this is the only reference, it will destroy the session itself as well
			clientSessionsById_.erase(clientSessionId);
		}
	};
}
