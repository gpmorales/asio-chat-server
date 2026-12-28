#pragma once

namespace chat {

	class ServerInterface {

	public:
		virtual ~ServerInterface() = default;

		virtual void acceptClientSessions() = 0;
	};
}
