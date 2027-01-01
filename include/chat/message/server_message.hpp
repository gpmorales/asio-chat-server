#pragma once
#include <cstddef>
#include <variant>
#include <boost/uuid/uuid.hpp>
#include <vector>

#include "message_type.hpp"


namespace chat::message {

	/*
	 * Sent from the Server to the Client upon successful Client identification
	 */
	class ReadyMessage {};

	/*
	 * Sent from the Server to the Client upon the arrival of a new Client to the Room
	 */
	class UserJoinMessage {
		boost::uuids::uuid roomId_;
		size_t nameLength_;
		std::string name_;

	public:

		UserJoinMessage(const boost::uuids::uuid& roomId_, const std::string& name): roomId_(roomId_), name_(name), nameLength_(name.size()) {
		}

		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<UserJoinMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			constexpr size_t messageHeaderSize = sizeof(roomId_) + sizeof(nameLength_);
			if (bytes.size() <= messageHeaderSize) {
				return std::nullopt;
			}

			UserJoinMessage message;

			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(roomId_));
			std::memcpy(&message.nameLength_, bytes.data() + sizeof(roomId_), sizeof(nameLength_));

			if (message.nameLength_ != bytes.size() - messageHeaderSize) {
				return std::nullopt;
			}

			message.name_.resize(message.nameLength_);
			std::memcpy(message.name_.data(), bytes.data() + messageHeaderSize, message.nameLength_);
			return message;
		}
	};

	/*
	 * Sent from the Server to the Client upon the exiting of a Client from the Room
	 */
	class UserLeftMessage {
		boost::uuids::uuid roomId_{};
		size_t nameLength_{};
		std::string name_;

	public:
		UserLeftMessage(const boost::uuids::uuid& roomId_, const std::string& name): roomId_(roomId_), name_(name), nameLength_(name.size()) {}

		boost::uuids::uuid getRoomId() const {
			return roomId_;
		}

		static std::optional<UserLeftMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			constexpr size_t messageHeaderSize = sizeof(roomId_) + sizeof(nameLength_);
			if (bytes.size() <= messageHeaderSize) {
				return std::nullopt;
			}

			UserLeftMessage message;

			std::memcpy(message.roomId_.data(), bytes.data(), sizeof(roomId_));
			std::memcpy(&message.nameLength_, bytes.data() + sizeof(roomId_), sizeof(nameLength_));

			if (message.nameLength_ != bytes.size() - messageHeaderSize) {
				return std::nullopt;
			}

			message.name_.resize(message.nameLength_);
			std::memcpy(message.name_.data(), bytes.data() + messageHeaderSize, message.nameLength_);
			return message;
		}
	};

	/*
	 * Sent from the Server to the Client upon the exiting of a Client from the Room
	 */
	class ChatEventMessage {
		boost::uuids::uuid roomId_{};
		size_t textLength_{};
		std::string text_{};

	public:
		ChatEventMessage(const boost::uuids::uuid roomId_, std::string text): roomId_(roomId_), text_(text), textLength_(text.size()) {}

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

		static std::optional<ChatEventMessage> parseFrom(const std::vector<uint8_t> &bytes) {
			constexpr size_t messageHeaderSize = sizeof(roomId_) + sizeof(textLength_);
			if (bytes.size() <= messageHeaderSize) {
				return std::nullopt;
			}

			ChatEventMessage message;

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


	using ServerMessage = std::variant<ReadyMessage, UserJoinMessage, UserLeftMessage, ChatEventMessage>;

	/**
	 *
	 * @param messageType
	 * @param bytes
	 * @return
	 */
	static std::optional<ServerMessage> parseServerMessage(const std::vector<uint8_t> &bytes, MessageType messageType) {
		switch (messageType) {
			case MessageType::READY:
				return ReadyMessage{};
			case MessageType::USER_JOINED:
				return UserJoinMessage::parseFrom(bytes);
			case MessageType::USER_LEFT:
				return UserLeftMessage::parseFrom(bytes);
			case MessageType::CHAT_EVENT:
				return ChatEventMessage::parseFrom(bytes);
			default:
				return std::nullopt;
		}
	}
}
