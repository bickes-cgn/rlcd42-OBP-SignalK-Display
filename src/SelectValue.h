// Page "SelectValue": while its menu is open, both buttons belong to the list (PageManager::button)
#pragma once
namespace SelectValue {
bool menuOpen();
enum Key { KEY_OK = 1, KEY_DOWN = 2, KEY_UP = 3, KEY_BACK = 4, KEY_CLOSE = 5 }; // soft keys of the menu
}
