#include "chat/util/byte_buffer.hpp"

#include <cstring>

namespace chat::util {

	std::vector<std::uint8_t> buildMessageByteBuffer(const Message& message) {
		std::vector<uint8_t> byteBuffer;
		byteBuffer.resize(message.getTotalSize());

		const Message::Header messageHeader = message.getHeader();

		std::memcpy(byteBuffer.data(), &messageHeader, sizeof(Message::Header));
		std::memcpy(byteBuffer.data() + sizeof(Message::Header), message.getBodyByteData(), message.getBodySize());
		return byteBuffer;
	}

}
