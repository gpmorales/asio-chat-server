#pragma once

#include <cstdint>

namespace chat::message {

	// Sent in the message header. Tells the receiver which body struct to parse.
	enum class MessageType : uint16_t {
		Identify,
		Join,
		Leave,
		Chat,
		Ready
	};
}
