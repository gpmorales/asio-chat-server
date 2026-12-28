#pragma once
#include <cstddef>
#include <boost/uuid/uuid.hpp>

#include "message_type.hpp"


namespace chat::message {

	struct Header {
		constexpr static uint32_t MAGIC_NUMBER = 0xCAFEBABE;

		uint32_t magicNumber = MAGIC_NUMBER;
		std::size_t bodyLength{}; // relevant for Chat MessageType
		message::MessageType messageType;
	};

}
