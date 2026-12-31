#include "chat/util/byte_buffer.hpp"

#include <cstring>

#include "chat/message/message_header.hpp"

namespace chat::util {

	static constexpr size_t JOIN_MESSAGE_SIZE = sizeof(message::JoinMessage);
	static constexpr size_t LEAVE_MESSAGE_SIZE = sizeof(message::LeaveMessage);
	static constexpr size_t READY_MESSAGE_SIZE = sizeof(message::ReadyMessage);

	template <class... Ts>
	struct overloaded : Ts... { using Ts::operator()...; };
	std::vector<std::uint8_t> buildServerMessageByteBuffer(const message::AnyMessage& message) {

		std::vector<uint8_t> byteBuffer;
		message::Header messageHeader = message::Header{};

		std::visit(overloaded{
			[&](const message::JoinMessage& joinMessage) {
				byteBuffer.resize(sizeof(messageHeader) + JOIN_MESSAGE_SIZE);
				messageHeader.messageLength = JOIN_MESSAGE_SIZE;
				messageHeader.messageType = message::MessageType::USER_JOINED;

				std::memcpy(byteBuffer.data(), &messageHeader, sizeof(message::Header));
				std::memcpy(byteBuffer.data() + sizeof(message::Header), joinMessage.getRoomId().data(), JOIN_MESSAGE_SIZE);
			},
			[&](const message::LeaveMessage& leaveMessage) {
				byteBuffer.resize(sizeof(messageHeader) + LEAVE_MESSAGE_SIZE);
				messageHeader.messageLength = LEAVE_MESSAGE_SIZE;
				messageHeader.messageType = message::MessageType::USER_LEFT;

				std::memcpy(byteBuffer.data(), &messageHeader, sizeof(message::Header));
				std::memcpy(byteBuffer.data() + sizeof(message::Header), leaveMessage.getRoomId().data(), LEAVE_MESSAGE_SIZE);
			},
			[&](const message::ChatMessage& chatMessage) {
				byteBuffer.resize(sizeof(messageHeader) + chatMessage.getSize());
				messageHeader.messageLength = chatMessage.getSize();
				messageHeader.messageType = message::MessageType::CHAT_EVENT;

				const size_t textLength = chatMessage.getTextLength();

				std::memcpy(byteBuffer.data(), &messageHeader, sizeof(message::Header));
				std::memcpy(byteBuffer.data() + sizeof(message::Header), chatMessage.getRoomId().data(), sizeof(boost::uuids::uuid));
				std::memcpy(byteBuffer.data() + sizeof(message::Header) + sizeof(boost::uuids::uuid), &textLength, sizeof(size_t));
				std::memcpy(
					byteBuffer.data() + sizeof(message::Header) + sizeof(boost::uuids::uuid) + sizeof(size_t),
					chatMessage.getText(),
					chatMessage.getTextLength()
					);
			},
			[&](const message::ReadyMessage&) {
				byteBuffer.resize(sizeof(messageHeader) + READY_MESSAGE_SIZE);
				messageHeader.messageLength = READY_MESSAGE_SIZE;
				messageHeader.messageType = message::MessageType::READY;

				std::memcpy(byteBuffer.data(), &messageHeader, sizeof(message::Header));
			},
			[&](const message::IdentityMessage& ) {
				throw std::logic_error("server should never be sending 'IDENTITY' type messages to Clients");
			}
		}, message);
		return byteBuffer;
	}

}
