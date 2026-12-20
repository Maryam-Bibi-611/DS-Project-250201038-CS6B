#pragma once
#include "AVLBook.h"
#include "BSTBook.h"
#include "SortedArrayBook.h"

// 1 = Sorted Array, 2 = BST, 3 = AVL
inline IOrderBook* makeBook(int which) {
    switch (which) {
        case 1:  return new SortedArrayBook();
        case 2:  return new BSTBook();
        default: return new AVLBook();
    }
}

inline const char* structureName(int which) {
    switch (which) {
        case 1:  return "Sorted Array";
        case 2:  return "BST";
        default: return "AVL";
    }
}