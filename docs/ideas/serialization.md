# Serialization features

A new std library for serialization should be written. This should integrate with host function. It should be a low friction library that allows you to put in or request any arbitrary type and return either binary or json representations of said objects and/or memory. Nested data structures and indirect links through refs should also be supported. The already present program_structure which also contains all metadata around types can internally be used to retrieve all required type information during serialization and deserialization.

Use nlohmann library for the json support.