#pragma once

#include "ArduinoJson.h"
#include "node.hpp"
#include <vector>

class nodes
{
    private:
        std::vector<node*> n;
        size_t GetNodePositionInVector(node* n);
    public:
        void AddNode(node* n);
        void RemoveNodeById(int32_t nodeId);
        uint16_t GetNumberOfNodes();
        node* GetNode(uint16_t n);
        node* GetNodeById(int32_t nodeId);
        void GetJSONArray(JsonArray jsonDocument);
        size_t size();
        nodes();
        ~nodes();
};
