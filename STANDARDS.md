## Code Standards

- Class names and other public things such as public functions are capitalized `CamelCase`
- Private function and variable names are lower case `camelCase`
- ENUM values and other constants are `SHOUTING_SNAKE_CASE`
- Classes are always preferred over namespaces. Default to writing a class; only refactor to a namespace when there is a very good reason to
- namespaces use `snake_case`
- The rule of 5 should be followed strictly. If you define a constructor, destructor, copy constructor, etc you have to define all of them. Most of the time that means defining them with `= delete`
- Descriptive variable names are always preffered. Do no use abreviations.
- Comments should typically explain why something is done, and rarely explain what is being done.
- Comments describe the code as it is now, never its history. Do not reference previous implementations, past refactors, or "the old way" — that just clutters the code.
- Never use the heap. The `new` keyword is strictly banned.
- Never use C-style arrays. Always use `std::array` with a fixed capacity when you need an array.
- All function definitions, and variables declared outside of functions must receive a doxygen comment that has a brief, args, and return section depending on whether the function provides arguments or a return.
- Classes are always preffered over namespaces. Always default to writing a class and only if there is a very good reason to switch to a namespace, should refactor your code to use a namespace
- When you refactor something - don't make reference to the old way that it used to be done. That just clutters up the comments.