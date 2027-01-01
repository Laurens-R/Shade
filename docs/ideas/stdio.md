# STD IO Functionality (#1)

Under /lib/std create/implement the standard library functions for console interaction and file IO. Primarily because these functionalities differ even from a C runtime perspective depending on the host platform (windows, maco, linux)

Make sure that under the /lib/std/shade folder the files console.shade and file.shade are create with all the right host bindings. Make sure that the bindings are created under std::console and std::files respectively.

Next to that make native host functions for filesystem manipulation. Same approach as before. Create filesystem.shade and place the bindings in the std::filesystem module namespace.

You can implement all the host functionality using the STL library in the native side of the runtime library. This is already platform agnostic and no need to reinvent the wheel there.

Furthermore I want you to implement host runtime element to work with time. Allowing to work with dates and time, measure differences in high resolution. implement in time.shade using the std::time module namespace

For all of the above create the appropriate structs, types, etc in the shade bindings. It can be that filesystem shade library files utilize the time shade files... which is fine because the runtime supports circular dependencies. 