#pragma once
#include "GwApi.h"

// list of all boat values that are in use (pages, header, helpers)
class BoatValueList {
public:
    static const int MAXVALUES = 200;
    GwApi::BoatValue *allBoatValues[MAXVALUES];
    int numValues = 0;
    bool addValueToList(GwApi::BoatValue *v);
    GwApi::BoatValue *findValueOrCreate(String name);
};
