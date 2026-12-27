module;

#include <portal/core/debug_macros.h>
#include <portal/core/log_macros.h>

module portal.serialization.archive;

DECLARE_LOGGER("portal::serialization");

namespace portal::serialization
{

ArchiveObject::ArchiveObject(ArchiveObject&& other) noexcept : property_map(std::exchange(other.property_map, {}))
{}

ArchiveObject& ArchiveObject::operator=(ArchiveObject&& other) noexcept
{
    property_map = std::exchange(other.property_map, {});
    return *this;
}
ArchiveObject::ArchiveObject(const ArchiveObject& other)
{
    for (auto& [key, prop]: other.property_map)
    {
        property_map[key] = Property{
                .value = Buffer::copy(prop.value),
                .type = prop.type,
                .container_type = prop.container_type,
                .elements_number = prop.elements_number
        };
    }
}

ArchiveObject& ArchiveObject::operator=(const ArchiveObject& other)
{
    if (&other == this)
        return *this;

    property_map.clear();
    for (auto& [key, prop]: other.property_map)
    {
        property_map[key] = Property{
                .value = Buffer::copy(prop.value),
                .type = prop.type,
                .container_type = prop.container_type,
                .elements_number = prop.elements_number
        };
    }
    return *this;
}

// NOLINTNEXTLINE(misc-no-recursion) - recursion follows archive tree depth
void ArchiveObject::update(const ArchiveObject& other)
{
    for (auto& [name, prop]: other.property_map)
    {
        if (prop.type == PropertyType::object)
        {
            switch (prop.container_type)
            {
                using enum PropertyContainerType;
                case object:
                {
                    const auto* other_object = other.get_object(name);
                    auto* child = get_object(name);
                    if (child != nullptr)
                        child->update(*other_object);
                    else
                        create_child(name)->update(*other_object);
                    break;
                }
                case array:
                {
                    const std::span other_objects = {prop.value.as<ArchiveObject*>(), prop.elements_number};

                    // Check if we already have this property as an array
                    auto& [value, type, container_type, elements_number] = get_property_from_map(name);
                    if (type == PropertyType::object && container_type == array &&
                        elements_number == prop.elements_number)
                    {
                        // Update each element in the existing array
                        const std::span our_objects = {value.as<ArchiveObject*>(), prop.elements_number};
                        for (size_t i = 0; i < prop.elements_number; ++i)
                        {
                            our_objects[i].update(other_objects[i]);
                        }
                    }
                    else
                    {
                        // Create a new array by copying from other
                        Buffer buffer = Buffer::create_array<ArchiveObject>(prop.elements_number);
                        const std::span new_objects = {buffer.as<ArchiveObject*>(), prop.elements_number};

                        for (size_t i = 0; i < prop.elements_number; ++i)
                        {
                            new (&new_objects[i]) ArchiveObject(other_objects[i]);
                        }

                        property_map[name] = Property{
                                .value = std::move(buffer),
                                .type = PropertyType::object,
                                .container_type = array,
                                .elements_number = prop.elements_number
                        };
                    }
                    break;
                }
                default:
                    LOGGER_ERROR("Invalid container type {} for property type object", prop.container_type);
                    break;
            }
        }
        else
        {
            property_map[name] = Property{
                    .value = Buffer::copy(prop.value),
                    .type = prop.type,
                    .container_type = prop.container_type,
                    .elements_number = prop.elements_number
            };
        }
    }
}

void ArchiveObject::add_property(const PropertyName& name, const char* t)
{
    add_property(name, std::string_view{t});
}

void ArchiveObject::add_property(const PropertyName& name, const std::filesystem::path& t)
{
    // On POSIX native() is already a narrow string, so skip the temporary that string() builds.
    // Generic lambda keeps the discarded branch uninstantiated (Windows native() is wstring).
    [&](const auto& path)
    {
        if constexpr (std::same_as<typename std::remove_cvref_t<decltype(path)>::value_type, char>)
            add_property(name, path.native());
        else
            add_property(name, path.string());
    }(t);
}

bool ArchiveObject::get_property(const PropertyName& name, std::filesystem::path& out)
{
    std::string_view string;
    if (!get_property<std::string_view>(name, string))
        return false;

    out = std::filesystem::path{string};
    return true;
}

ArchiveObject* ArchiveObject::create_child(const PropertyName name)
{
    Property child_property{
            .value = Buffer::create<ArchiveObject>(),
            .type = PropertyType::object,
            .container_type = PropertyContainerType::object,
            .elements_number = 1
    };

    const auto& new_node = add_property_to_map(name, std::move(child_property));
    return new_node.value.as<ArchiveObject*>();
}

ArchiveObject* ArchiveObject::get_object(const PropertyName name) const
{
    const auto prop = find_property(name);
    if (prop.type == PropertyType::invalid || prop.container_type != PropertyContainerType::object)
    {
        return nullptr;
    }
    return prop.value.as<ArchiveObject*>();
}

PropertyView ArchiveObject::find_property(const PropertyName name) const
{
    const auto it = property_map.find(name);
    if (it == property_map.end())
        return {};
    return it->getValue().view();
}

Property& ArchiveObject::get_property_from_map(const PropertyName name)
{
    return property_map[name];
}

const Property& ArchiveObject::get_property_from_map(const PropertyName name) const
{
    return property_map.at(name);
}

Property& ArchiveObject::add_property_to_map(PropertyName name, Property&& property)
{
    auto& prop = get_property_from_map(name);
    PORTAL_ASSERT(
            prop.type == PropertyType::invalid || prop.type == property.type,
            "Property {} already exists with a different type",
            name
    );
    prop = std::move(property);
    return prop;
}

} // namespace portal::serialization
