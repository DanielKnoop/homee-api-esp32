#pragma once

#include "ArduinoJson.h"
#include "nodeattributes.hpp"
#include <vector>

class node
{
    private:
        int32_t id = 0;
        String name = ""; 
        uint32_t profile = 0;
        String image = "default";
        uint8_t favorite = 0;
        uint8_t order = 1;
        uint8_t protocol = 3;
        uint8_t routing = 0;
        uint8_t state = 1;
        uint32_t state_changed = 1618853497;
        uint32_t added = 1618853497;
        uint8_t history = 0;
        uint8_t cube_type = 3;
        String note = "";
        uint8_t services = 4;
        String phonetic_name = "";
        uint8_t owner = 1;
        uint8_t security = 0;
        std::vector<nodeAttributes*> attributes;

        uint16_t calculateNextInstance(uint16_t _type);
        uint32_t getTimestamp();
    public:
        node(uint32_t id, uint32_t profile, const String& name);
        ~node();
        nodeAttributes* AddAttributes(nodeAttributes* attributes);
        void AddJSONArrayElement(JsonArray jsonArray);
        void AddJSONObject(JsonObject jsonObject);
        // Wie AddJSONObject, aber ohne die Attribute.
        void AddJSONProperties(JsonObject jsonObject);
        uint16_t GetNumberOfAttributes();
        nodeAttributes* GetAttribute(uint16_t n);
        size_t size();
        void setImage(const String& _image);
        String getImage();
        int32_t getId() {return id;};
        void setState(uint8_t _state);
        uint8_t getState() { return this->state; };
        void setNote(const String& _note) { this->note = _note; }
        String getNote() { return this->note; }
};
