# More attributes

## Memory Alignment

Add a @align attribute that takes an alignment in bytes. When set to structs it determines the alignment of its fields and ensures that any instance of that struct is put on an address that aligns with the alignment (it might be padded with bytes before or after depending on alignment and attributes). It may also be applied to a variable/member declaration to ensure it is accessed on an aligned address.

## Platform/OS based conditions

Add an @platform followed by windows, macos or linux parameter to conditionally compile a struct, function or method. Multiple @platform attributes may be added. No @platform attribute always tries to compile despite the platform.

## 