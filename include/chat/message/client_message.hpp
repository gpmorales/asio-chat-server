#pragma once

#include <vector>
#include <boost/asio/buffer.hpp>
#include <boost/uuid/uuid.hpp>
#include "message_type.hpp"
#include <variant>

#include "server_message.hpp"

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
		boost::uuids::uuid roomId_{};

	public:
		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<JoinMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			if (bytes.size() != sizeof(roomId_)) {
				return std::nullopt;
			}

			JoinMessage message;
			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(roomId_));
			return message;
		}
	};

	/*
	 * Client requests to leave a Room
	 */
	class LeaveMessage {
		boost::uuids::uuid roomId_{};

	public:
		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<LeaveMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			if (bytes.size() != sizeof(roomId_)) {
				return std::nullopt;
			}

			LeaveMessage message;
			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(roomId_));

			return message;
		}
	};

	/*
	 * Client requests to establish session, must identify themselves first
	 */
	class IdentifyMessage {
		boost::uuids::uuid clientToken_{};
		size_t nameLength_{};
		std::string name_;

	public:
		boost::uuids::uuid getClientToken() const {
			return clientToken_;
		}

		static std::optional<IdentifyMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			constexpr size_t messageHeaderSize = sizeof(clientToken_) + sizeof(nameLength_);
			if (bytes.size() <= messageHeaderSize) {
				return std::nullopt;
			}

			IdentifyMessage message;

			std::memcpy(message.clientToken_.data(), bytes.data(), sizeof(clientToken_));
			std::memcpy(&message.nameLength_, bytes.data() + sizeof(clientToken_), sizeof(size_t));

			if (message.nameLength_ != bytes.size() - messageHeaderSize) {
				return std::nullopt;
			}

			message.name_.resize(message.nameLength_);
			std::memcpy(message.name_.data(), bytes.data() + messageHeaderSize, message.nameLength_);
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
			constexpr size_t messageHeaderSize = sizeof(roomId_) + sizeof(textLength_);
			if (bytes.size() <= messageHeaderSize) {
				return std::nullopt;
			}

			ChatMessage message;

			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(roomId_));
			std::memcpy(&message.textLength_, bytes.data() + sizeof(roomId_), sizeof(size_t));

			if (message.textLength_ != bytes.size() - messageHeaderSize) {
				return std::nullopt;
			}

			message.text_.resize(message.textLength_);
			std::memcpy(message.text_.data(), bytes.data() + messageHeaderSize, message.textLength_);
			return message;
		}
	};


	using ClientMessage = std::variant<JoinMessage, ChatMessage, LeaveMessage, IdentifyMessage>;

	/**
	 *
	 * @param bytes
	 * @param messageType
	 * @return
	 */
	static std::optional<ClientMessage> parseClientMessage(const std::vector<uint8_t> &bytes, MessageType messageType) {
		switch (messageType) {
			case MessageType::IDENTIFY:
				return IdentifyMessage::parseFrom(bytes);
			case MessageType::JOIN:
				return JoinMessage::parseFrom(bytes);
			case MessageType::LEAVE:
				return LeaveMessage::parseFrom(bytes);
			case MessageType::CHAT_SEND:
				return ChatMessage::parseFrom(bytes);
			default:
				return std::nullopt;
		}
	}
}
