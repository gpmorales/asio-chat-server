#pragma once

#include <boost/uuid/uuid.hpp>

namespace chat::util {

	// Returns a new random uuid
	boost::uuids::uuid generateUuid();

}
