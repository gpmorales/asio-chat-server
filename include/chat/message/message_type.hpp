#pragma once

#include <string>

namespace chat::message {

	// Sent in the message header. Tells the receiver which body struct to parse.
	enum class MessageType : uint16_t {
		// Client to server
		IDENTITY = 1,
		JOIN,
		LEAVE,
		CHAT_SEND,

		// Server to client
		READY = 100,
		USER_JOINED,
		USER_LEFT,
		CHAT_EVENT,
	};

	inline std::string toName(MessageType messageType) {
		switch (messageType) {
			case MessageType::IDENTITY:
				return "IDENTITY";
			case MessageType::JOIN:
				return "JOIN";
			case MessageType::LEAVE:
				return "LEAVE";
			case MessageType::CHAT_SEND:
				return "CHAT";
			case MessageType::READY:
				return "READY";
			case MessageType::USER_JOINED:
				return "USER_JOINED";
			case MessageType::USER_LEFT:
				return "USER_LEFT";
			case MessageType::CHAT_EVENT:
				return "CHAT_EVEN";
		}

		throw std::invalid_argument("Unknown MessageType");
	}
}
