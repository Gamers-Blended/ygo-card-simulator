#pragma once

#include "catalog/Card.h"

#include <string_view>
#include <vector>

// Turns a ygoprodeck cardinfo.php response into catalog::Card values
// Response shape (only the fields read; everything else is ignored):
// {
//   "data": [
//     {
//       "id": 89631139, "name": "...", "type": "Normal Monster", "desc": "...",
//       "card_sets":   [ { "set_name": "...", "set_code": "LOB-001", "set_rarity": "Ultra Rare" } ],
//       "card_images": [ { "image_url": "https://images.ygoprodeck.com/images/cards/89631139.jpg" } ]
//     }
//   ]
// }

namespace ygo::sync {

// Parses whole response, keeping cards in the order the API sent them
// "desc" may be empty; "card_sets" may be missing (a card never printed in a set), giving no printings
// Only the first entry of "card_images" is kept: usually the main art, but not always
// (see the artwork item in design doc Section 12)
//
// Throws SyncError if text isn't valid JSON, or a required field is missing, has the wrong type,
// or is an empty string. Messages name the place, e.g. "data[3].card_sets[1]: missing field ..."
std::vector<catalog::Card> parseCardInfo(std::string_view jsonText);

} // namespace ygo::sync
