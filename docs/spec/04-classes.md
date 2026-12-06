# 4. Classes (F2)

## Declaration

```sag
abstract class Animal impl Named {
  prv const name: String;
  pub var age: i32;

  pub fn new(self, name: String, age: i32) {
    self.name = name;
    self.age = age;
  }

  pub fn display_name(self) -> String { self.name }
  pub abstract fn speak(self) -> String;
}

class Dog extends Animal {
  pub fn new(self, name: String) {
    zod.new(name, 0);
  }

  pub override fn speak(self) -> String { `${self.display_name()} says woof` }
}

const dog = new Dog("Rex");
```

- Fields and methods are declared inside the class body. There are no `impl` blocks. Every
  field is `const` or `var` (see [mutability](03-memory.md#class-field-mutability-f2)).
- Methods take `self` explicitly as their first parameter, never `var self`; inside them,
  members are accessed through `self`. `self` is a reference to the instance: methods can
  modify its `var` fields, and `self` itself cannot be reassigned.
- Fields and functions of a class share one namespace.

## Visibility of members

- Every class member (field, [constant](03-memory.md#constants-of-types) or method) **must**
  declare `pub`, `prv` or `pro`.
- `pub`: visible wherever the class is visible.
- `prv`: visible only inside the declaring class. Subclasses cannot access it.
- `pro` ([ADR-0122](../adr/0122-callbacks-protected-simd-and-packages.md), Q854 and Q855), as
  C#'s `protected`: visible inside the declaring class and its subclasses, at any depth, and
  nowhere else (`E0205`). Fields, methods and the initializer can be `pro`; static functions and
  constants cannot, nor members of structs and enums (`E0100`). A `pro` initializer builds
  instances only through `zod.new(...)` in subclasses. An `override` keeps the visibility of the
  method it overrides, `pro` or `pub` (`E0327`), and a `pro` method cannot implement an interface
  (`E0329`). `pro` is a keyword only before a member: elsewhere it is an ordinary name.

## Construction

- The constructor is `pub fn new(self, ...)` (or `prv fn new(self, ...)`). It is an
  **initializer**: like a method, it declares `self` first, which is the instance being
  initialized, already allocated. It has no return type. A `new` without `self` is an error
  (E0324) ([ADR-0035](../adr/0035-explicit-self-in-initializers.md)).
- Objects are created with `new ClassName(args)`, which allocates and calls `new`. A `prv`
  initializer can only be used inside the class.
- A class without fields may omit `new`; it then has an implicit `new(self)` without parameters. A
  class with fields must declare it. Fields have no initializers in their declaration: a
  `const` with a value is a [constant of the class](03-memory.md#constants-of-types), not a
  field.
- Every field, `const` and `var`, must be assigned before `new` returns: at the end of its body
  and at every `return`. A `const` field is assigned exactly once. No field is read before it is
  assigned, and `self` cannot be used otherwise (calling its methods, passing it along) until
  every field is assigned.
- In a subclass, `zod.new(...)` **must be the first statement** of `new` when an ancestor has
  an initializer; it runs the nearest one, after which the inherited fields count as assigned.
  It is an error anywhere else. A subclass without fields of its own may omit `new` when that
  inherited initializer takes no arguments; it then runs implicitly. Initializers are not
  inherited: `new Dog(...)` always runs `Dog`'s.
- While a parent's initializer runs, the instance behaves as the parent: methods called on
  `self` (directly or through other code) run the parent's implementations, never an
  `override` of the subclass, whose fields are not assigned yet. Calling an abstract method at
  that point panics.
- `new` cannot be called as `ClassName::new(...)`. Other functions without `self` are static
  and are called as `ClassName::name(...)`:

```sag
class Dog extends Animal {
  pub fn new(self, name: String) { zod.new(name, 0); }
  pub fn puppy() -> Dog { new Dog("Puppy") }
}

const d = Dog::puppy();
```

## Inheritance

- `class A extends B`: single inheritance only. There is no multiple class inheritance.
- Every class can be inherited and every method can be overridden. There is no `open` and no
  `final` keyword.
- A subclass inherits the fields and methods of its ancestors; `prv` ones stay accessible only
  inside the class that declares them. Static functions are not inherited: `Animal::create()`
  is never `Dog::create()`. A class cannot redeclare a name it inherits, except to override a
  public method.
- An overriding method **must** be marked `override`. Overriding without `override`, or
  marking `override` without a parent method, is an error. The override has exactly the same
  parameters and return type, and is `pub`; `prv` methods cannot be overridden.
- `zod.method(...)` calls the parent implementation directly. `zod` exists only in the methods
  and initializer of a subclass, as the receiver of `zod.method(...)` or `zod.new(...)`.
- Only classes can be extended, and a chain of `extends` cannot loop. A class may extend a
  class of another module if it is visible.
- Dispatch: methods are virtual by default. The compiler sees the whole program and must
  devirtualize calls to methods that no subclass overrides.

## Subtyping

- An instance can be used wherever one of its ancestors is expected: as an argument, in an
  assignment, as a result, in a field, and as an element of an array literal or the value of
  `Some(...)` whose type is known (`const animals: [Animal; 2] = [dog, cat];`).
- The branches of an `if` or `match` take the expected type, or the ancestor when one
  branch's class is an ancestor of the other's.
- Containers have no variance: an existing `Option<Dog>` or `[Dog; 2]` is not an
  `Option<Animal>` or `[Animal; 2]`.
- `==`/`!=` compare instances of related classes by identity.

### Testing the class of an instance

Rationale: [ADR-0120](../adr/0120-engine-language-features.md), Q844, as C#'s `is` and `as`.

```sag
for component in components {      // List<Component>, an interface
  if let Some(body) = component as Rigidbody {
    body.velocity = velocity;
  }
}

const moving = base is Rigidbody;   // bool
```

- `value is Class` is a `bool`: whether the class of the instance is `Class` or one of its
  subclasses. `value as Class` is an `Option<Class>` holding the instance when it is one, and
  `None` otherwise.
- `value` is a class instance or an interface value. `Class` is a class with its type arguments,
  or a type parameter, which a type argument that is not a class makes `false` and `None`.
- Testing for an interface, a value of another type, or two classes neither of which extends the
  other (`body is Sprite`) is an error (`E0305`).
- `is` and `as` have the same precedence, higher than the arithmetic operators: `a is B && c` is
  `(a is B) && c`.
- Every instance knows its class when the program runs: `is` and `as` compare the `TypeId`s of
  its class and of its parents, so an instance a [plugin](10-ffi.md#plugins) created is of the
  classes of the program that loaded it ([ADR-0123](../adr/0123-plugins.md), Q860).

## Decorators

Rationale: [ADR-0121](../adr/0121-decorators-and-cpp-sources.md), Q847–Q850, as TypeScript's decorators.

```sag
use std::reflect;

@decorator
pub fn Property(field: reflect::Field, label: String) {
  editor::register(field, label);
}

@component("Player controller")
class Player {
  @Property("Speed") @sync
  pub var speed: f32;
}

const speed: Option<f32> = reflect::get(field, player);
reflect::set(field, player, 2.5);
```

- A decorator is a function marked `@decorator`, with any name. Its first parameter says what it
  decorates: a `reflect::Class`, a `reflect::Field` or a `reflect::Method`. The other parameters
  are the arguments written after its name. It returns nothing, and is not generic, `async`,
  `unsafe` or `extern "C"` (`E0105`).
- `@name` or `@name(args)`, also with a path (`@editor::property`), goes before a class, a field
  of a class or a method of a class, as many as wanted. The arguments are any expressions.
  Decorators on other items, on generic classes or on constants, a function not marked
  `@decorator`, or a decorator of fields on a class or a method, are errors (`E0105`).
- The program calls each decorator once, before `main`, with the description of what it
  decorates: the classes in the order they are declared, and in each those of the class first and
  then those of its members in order. A decorator does not change what it decorates. A library
  used from C, without `main`, runs none.
- `reflect::get<T>(field, instance)` gives the field of an instance or interface value as
  `Option<T>`: `None` when the class of the instance is not the field's class or a subclass, or
  `T` is not the field's type. `reflect::set(field, instance, value)` changes a `var` field the
  same way, and returns whether it did. `weak` fields give `None` and `false`. Passing a value
  that is not an instance is an error (`E0300`).

## Values and destruction

- Class values are references: assigning or passing one shares the instance (ARC).
- `==` and `!=` compare identity. Classes cannot be interpolated or compared with `<`.
- Instances are destroyed when their last strong reference goes away (see
  [memory](03-memory.md#automatic-reference-counting-f2)).

### `Drop`

Rationale: [ADR-0096](../adr/0096-streams-files-and-drop.md), Q655. A class implementing the
prelude's `interface Drop { fn drop(self); }` runs its `drop` when its last strong reference
goes, before its fields are released, as Swift's `deinit`:

```sag
class Connection impl Drop {
  pub const name: String;

  pub fn new(self, name: String) { self.name = name; }
  pub fn drop(self) { println!(f"closing {self.name}"); }
}

{
  const connection = new Connection("db");
}   // closing db
```

- Only classes implement `Drop` (`E0329`): structs and enums are copied, so no copy is the last.
- `drop` runs once per instance, then the fields are released, so a field that is itself a
  `Drop` runs its own after. Instances whose last references go together are dropped in the
  order those references went: the elements of a list first to last, the locals of a scope from
  the last declared.
- `drop` is a virtual method: a subclass implementing it calls `zod.drop()` to run its parent's.
  Calling `drop` in any other way is an error (`E0314`); the last reference going calls it.
- Inside `drop`, `self` can be copied and passed; what holds a copy must let it go before `drop`
  returns. If `self` still has a strong reference then (it was stored in a field, a list or a
  static), the program panics (`drop kept a reference to its instance`).
- Instances in a cycle that `weak` does not break are never freed, so their `drop` never runs; a
  panic and `exit()` end the program without running it, as in Rust.

## Weak references

```sag
class Person {
  pub weak var team: Option<Team>;
}
```

- `weak` marks a `var` field of a class with type `Option<C>`, where `C` is a class (or, from
  F2 increment 4, an interface). It does not keep the instance alive. Struct fields, `const`
  fields and other types cannot be `weak`.
- Like every field, a `weak` field is assigned in `new` (usually `None`).
- Reading the field gives a strong `Option<C>`: `None` once the instance has been destroyed.
  Assigning `Some(x)` makes the field refer weakly to `x`.
- An instance's fields are released when its last strong reference goes away; its memory is
  freed once no weak reference to it remains.
- There are no `weak` local bindings in the MVP, and no warnings about cycles between class
  fields. `weak` captures in closures are post-MVP.

## Abstract classes

- `abstract class` cannot be instantiated with `new`, but it may declare `new` for its
  subclasses (`zod.new(...)`) and it can be used as a type.
- `abstract fn` has no body (`pub abstract fn speak(self) -> String;`), is a public method, and
  must be implemented (with `override`) by the first concrete subclass.
- A class with any abstract method must itself be `abstract`.

## Interfaces on classes

`class Dog extends Animal impl Named, Display { ... }`: `extends` names at most one class;
`impl` names one or more interfaces separated by commas. A class can also implement interfaces
in [`impl ... for` blocks](05-interfaces-generics.md#impl--for-blocks), which its subclasses
inherit. See [interfaces](05-interfaces-generics.md).
