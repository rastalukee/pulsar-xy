// SPDX-License-Identifier: MIT
#pragma once
#include <opxy/page_header.hpp>

namespace pulsar {
// Matches resources.display in definition.json: no mutable outlines; 35 nodes (the
// header's eight bar nodes, then the 27 dots); 18 text slots (the header's 16, then the
// line's two columns); one palette entry, parked off screen.
using Frame = opxy::draw::Frame<0, 0, 35, 18, 1>;
struct DisplayState { opxy::draw::PageHeader header; };
}
