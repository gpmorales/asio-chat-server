# Hints

## How to pass a parameter

Choose by what the parameter costs to copy, not by consistency with other parameters.

| Parameter type              | Standard way to pass it              |
|-----------------------------|--------------------------------------|
| Owns heap memory (`vector`) | `&&`, or by value plus `std::move`   |
| Small, trivially copyable   | By value                             |
| Large, read-only            | `const T&`                           |
