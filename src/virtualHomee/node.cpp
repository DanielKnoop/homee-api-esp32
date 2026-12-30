#include "node.hpp"

namespace {

// Vergibt die ID des Attributs an Position position. Jeder Node hat 101 IDs,
// danach beginnen die des nächsten Nodes. Weitere Attribute bekommen deshalb IDs
// aus einem eigenen Bereich ab 2^30. Die ersten 101 IDs dürfen sich nicht ändern,
// weil gekoppelte homees sie gespeichert haben. Eindeutig bis Node-ID 16383.
uint32_t defaultAttributeId(int32_t nodeId, uint16_t position)
{
    constexpr uint32_t idsPerNode = 101;
    if (position < idsPerNode) return position + idsPerNode * nodeId;
    return 0x40000000UL | ((static_cast<uint32_t>(nodeId) & 0x3FFF) << 16) | position;
}

} // namespace

size_t node::size()
{
    size_t s = 325 + this->name.length() + this->phonetic_name.length() 
        + this->image.length() + this->note.length() ;
    for(uint16_t i = 0; i < this->GetNumberOfAttributes(); i++)
    {
        s += this->GetAttribute(i)->size();
    }
    return s;
}

uint16_t node::GetNumberOfAttributes()
{
    return this->attributes.size();
}

nodeAttributes* node::GetAttribute(uint16_t n)
{
    if(n < this->GetNumberOfAttributes())
    {
        return attributes[n];
    }
    return nullptr;
}

node::node(uint32_t id, uint32_t profile, const String& name)
{
    this->id = id;
    this->name = name;
    this->profile = profile;
}

uint16_t node::calculateNextInstance(uint16_t _type)
{
    uint16_t occurrence = 0;
    for (int i = 0; i < this->GetNumberOfAttributes(); i++)
    {
        if(this->GetAttribute(i)->getType() == _type)
        {
            occurrence++;
        }
    }
    return occurrence;
}

nodeAttributes* node::AddAttributes(nodeAttributes* attribute)
{
    attribute->setNodeId(this->id);
    if(attribute->getId() == 0)
    {
        attribute->setId(defaultAttributeId(this->id, this->GetNumberOfAttributes()));
    }
    attribute->setInstance(this->calculateNextInstance(attribute->getType()));
    this->attributes.push_back(attribute);
    return attribute;
}

void node::AddJSONProperties(JsonObject jsonObject)
{
    jsonObject["id"] = this->id;
    jsonObject["name"] = this->name;
    jsonObject["profile"] = this->profile;
    jsonObject["image"] = this->image;
    jsonObject["favorite"] = this->favorite;
    jsonObject["order"] = this->order;
    jsonObject["protocol"] = this->protocol;
    jsonObject["routing"] = this->routing;
    jsonObject["state"] = this->state;
    jsonObject["state_changed"] = this->state_changed;
    jsonObject["added"] = this->added;
    jsonObject["history"] = this->history;
    jsonObject["cube_type"] = this->cube_type;
    jsonObject["note"] = this->note;
    jsonObject["services"] = this->services;
    jsonObject["phonetic_name"] = this->phonetic_name;
    jsonObject["owner"] = this->owner;
    jsonObject["security"] = this->security;
}

void node::AddJSONObject(JsonObject jsonObject)
{
    this->AddJSONProperties(jsonObject);
    JsonArray attributes = jsonObject["attributes"].to<JsonArray>();
    for(int i = 0; i < this->GetNumberOfAttributes(); i++)
    {
        JsonObject attribute = attributes.add<JsonObject>();
        this->attributes[i]->GetJSONObject(attribute);
    }    
}

void node::AddJSONArrayElement(JsonArray jsonArray)
{
    JsonObject jsonObject = jsonArray.add<JsonObject>();
    this->AddJSONObject(jsonObject);
}

String node::getImage() 
{
    return this->image;
}

void node::setImage(const String& _image)
{
    this->image = _image;
}

node::~node()
{
    for(int i = 0; i < this->GetNumberOfAttributes(); i++)
    {
        delete attributes[i];
    }
    attributes.clear();
}

void node::setState(uint8_t _state)
{
    this->state = _state;
    this->state_changed = getTimestamp();
}

uint32_t node::getTimestamp()
{
    return (uint32_t)time(NULL);
}