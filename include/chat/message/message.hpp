#pragma once

#include <vector>
#include <boost/asio/buffer.hpp>
#include <boost/uuid/uuid.hpp>

#include "message_type.hpp"

// A Message is one unit of data sent between the server and a client.
//
// TCP (Transmission Control Protocol) carries only bytes, so a Message has two parts:
//   - Header: a fixed-size, trivially copyable struct. It is sent as raw bytes.
//   - Body:   a std::vector<std::uint8_t> of variable length. Its heap bytes, 'v.data()', are sent as-is.
//
// The receiver reads sizeof(Header) bytes first. Header::bodyLength then tells it
// how many body bytes to read next.

namespace chat::message {
	static constexpr size_t MAX_MESSAGE_BODY_SIZE = 1024;

	/*
	 * Client requests to join a Room
	 */
	class JoinMessage {
		static constexpr size_t WIRE_SIZE = 16;
		boost::uuids::uuid roomId_{};

	public:
		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<JoinMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			if (bytes.size() != WIRE_SIZE) {
				return std::nullopt;
			}
			JoinMessage message;
			std::memcpy(message.roomId_.data(), bytes.data(), WIRE_SIZE);
			return message;
		}
	};

	/*
	 * Client requests to leave a Room
	 */
	class LeaveMessage {
		static constexpr size_t WIRE_SIZE = 16;
		boost::uuids::uuid roomId_{};

	public:
		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<LeaveMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			if (bytes.size() != WIRE_SIZE) {
				return std::nullopt;
			}
			LeaveMessage message;
			std::memcpy(message.roomId_.data(), bytes.data(), WIRE_SIZE);
			return message;
		}
	};

	/*
	 * Client requests to establish session, must identify themselves first
	 */
	class IdentityMessage {
		boost::uuids::uuid clientToken_{};
		size_t nameLength_{};
		std::string name_;

	public:
		boost::uuids::uuid getClientToken() const {
			return clientToken_;
		}

		static std::optional<IdentityMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			IdentityMessage message;

			std::memcpy(message.clientToken_.data(), bytes.data(), sizeof(boost::uuids::uuid));

			std::memcpy(&message.nameLength_, bytes.data() + sizeof(boost::uuids::uuid), sizeof(size_t));
			if (message.nameLength_ != bytes.size() - sizeof(size_t)) {
				return std::nullopt;
			}

			std::memcpy(message.name_.data(), bytes.data() + sizeof(boost::uuids::uuid) + sizeof(size_t), message.nameLength_);

			return message;
		}
	};

	/*
	 * Client sends utf8 encoded content to a Room
	 */
	class ChatMessage {
		boost::uuids::uuid roomId_{};
		size_t textLength_{};
		std::string text_{};

	public:
		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		const char* getText() const {
			return text_.data();
		}

		size_t getTextLength() const  {
			return textLength_;
		}

		size_t getSize() const {
			return sizeof(boost::uuids::uuid) + sizeof(size_t) + textLength_;
		}

		static std::optional<ChatMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			ChatMessage message;
			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(boost::uuids::uuid));
			std::memcpy(&message.textLength_, bytes.data(), sizeof(size_t));

			if (message.textLength_ != bytes.size() - sizeof(size_t)) {
				return std::nullopt;
			}

			std::memcpy(message.text_.data(), bytes.data(), message.textLength_);
			return message;
		}
	};

	/*
	 * Server sends to Client to notify of successful handshake and that the Client is now in the Room
	 */
	class ReadyMessage {
	};


	using AnyMessage = std::variant<JoinMessage, ChatMessage, LeaveMessage, ReadyMessage, IdentityMessage>;


	/**
	 *
	 * @param messageType
	 * @param bytes
	 * @return
	 */
	static std::optional<AnyMessage> parseMessage(const std::vector<uint8_t> &bytes, MessageType messageType) {
		switch (messageType) {
			case MessageType::IDENTITY:
				return IdentityMessage::parseFrom(bytes);
			case MessageType::JOIN:
				return JoinMessage::parseFrom(bytes);
			case MessageType::LEAVE:
				return LeaveMessage::parseFrom(bytes);
			case MessageType::CHAT_SEND:
				return ChatMessage::parseFrom(bytes);
			default:
				return std::nullopt;
		};
	}
}
