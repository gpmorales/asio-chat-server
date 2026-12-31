#pragma once

#include <cstdint>
#include <vector>

#include "../message/message.hpp"

namespace chat::util {

	// Copies a Message into one contiguous byte buffer: [Header bytes..., body bytes...]
	std::vector<std::uint8_t> buildServerMessageByteBuffer(const Message& message);

}
