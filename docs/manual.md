# The Rita language manual

Rita is a small language for stating the *goals* of a system instead of the
steps to reach them. A Rita program declares what the system can perceive
(inputs), what it can decide (outputs), and a set of rules that say which
relations between the two are desirable and how much each one matters. The
Rita runtime evolves a population of candidate programs and uses the rules to
score them.

This manual describes the language: the text of a `.rta` file and what it
means. Building the library, the host API and the runtime settings are covered
in the [readme](../readme.md).

## 1. A first program

```text
/* learn to multiply two numbers */
input
  x1 real
  x2 real
output
  product real (1.0, 4.0)
rules
  dontcare -> product == x1 * x2 : 20
```

The host application sets `x1` and `x2`, the runtime produces a `product` for
every individual of the population, and the single rule gives up to 20 points
of credit to an individual according to how close its `product` is to
`x1 * x2`.

## 2. Program structure

A program has three sections, in this order:

```text
input
  <declarations>
output
  <declarations>
rules
  <rules>
```

- `input` comes first and declares what the host tells the program: sensors
  and measurements.
- `output` declares what the program decides: actuators, parameters, choices.
- `rules` is required and holds the rules that score the outputs.

Line breaks and indentation carry no meaning. Declarations and rules simply
follow one another, with no separator.

## 3. Lexical elements

**Comments.** Both forms are accepted anywhere:

```text
/* a block comment,
   which may span lines */
// a line comment
```

**Identifiers** start with a letter or an underscore, followed by letters,
digits or underscores (`[a-zA-Z_][a-zA-Z_0-9]*`). They are case sensitive.

**Reserved words** cannot be used as identifiers:

```text
input  output  rules  real  number  int  bool  char  anon_context
context  dontcare  increase  decrease  contains
```

**Numbers** are decimal literals such as `12`, `1.5`, `.5` and `-3`. There is
no exponent notation: write `1000000`, not `1e6`. A `-` directly before a
number, in a place where a value is expected, is the sign of that number;
elsewhere it is the subtraction operator.

**Text literals** are written `"text"` for a string and `'A'` for a single
character.

## 4. Declarations

A declaration is a name followed by a type, with an optional array size and an
optional range:

```text
<name> <type>
<name> <type> [N]
<name> <type> (min, max)
```

```text
input
  temperature real (0.0, 100.0)
  retries     int  (0, 10)
  enabled     bool
  flag        char
  tag         char [8]
output
  throttle    real (-1.0, 1.0)
  action_id   int  (0, 4)
  should_run  bool
```

### 4.1 Types

| Type | Meaning |
| --- | --- |
| `real` | A double-precision floating point value. `number` is accepted as an older name for `real`. |
| `int` | An integer value. It is rounded when it crosses between the program and the host. |
| `bool` | A truth value. When it crosses between the program and the host it becomes `1.0` if the value is `>= 0.5`, and `0.0` otherwise. |
| `char` | A single character (one byte). |

### 4.2 Arrays

`<name> <type> [N]` declares an array of `N` elements, where `N` is a positive
integer literal. Indices start at 0.

### 4.3 Ranges

`(min, max)` limits a `real` or `int` variable. Other types cannot have a
range.

- An **input** value outside its range is clamped to the nearest limit.
- An **output** value is squashed smoothly into the range, so the order
  between two raw values is kept. For an `int`, the range is applied before
  the value is rounded.

Give every output a range whenever the host has real limits for it: it tells
the search where to look.

### 4.4 Anonymous context

An input section may also declare unnamed buffers:

```text
anon_context real [N]
anon_context int  [N]
anon_context bool [N]
anon_context char [N]
```

An anonymous context is raw data the host gives to the evolving program
without naming each position. It is input only, and since it has no name,
rules cannot refer to it. Use it for state the program should be able to use
but that no rule needs to mention.

## 5. Rules

A rule has three parts:

```text
<scenario> -> <expectation> : <credit>
```

- The **scenario** says when the rule applies.
- The **expectation** says what is wanted in that situation.
- The **credit** is a single number that says how much it matters. A positive
  credit rewards meeting the expectation; a negative credit punishes it.

```text
/* if a wall is ahead, moving forward is bad */
wall_forward >= 0.0 -> forward : -1
```

Scenario and expectation are both *clauses* (section 6). Either one may be the
word `dontcare`:

- `dontcare -> <expectation> : <credit>` applies always.
- `<scenario> -> dontcare : <credit>` gives the full credit whenever the
  scenario holds. This is how a situation itself is marked as good or bad:

```text
touch_sensor == 2.0 -> dontcare : -2   /* touching a wall is bad */
touch_sensor == 3.0 -> dontcare : 2    /* touching energy is good */
```

Use `dontcare` on its own, not joined to other clauses with `&&` or `||`.

### 5.1 How a rule is scored

A rule is evaluated in two phases:

1. **Does it apply?** The scenario is evaluated with ordinary true/false
   logic. If it is false, the rule contributes nothing.
2. **How well is it met?** The expectation is evaluated with fuzzy logic and
   yields a score from 0.0 (not met at all) to 1.0 (fully met).

The rule then contributes

```text
applied_credit = credit * expectation_score
```

and the credit of an individual for one step is the sum over all the rules
that applied. The graded score is what lets evolution make progress: an
individual that is *closer* to an expectation earns more than one that is far
from it, long before any of them meets it exactly.

A variable that a scenario does not mention does not affect whether the rule
applies.

## 6. Clauses

A clause is one or more conditions joined by `&&` (and) and `||` (or). A
condition may be negated with `!`.

| Condition | Example |
| --- | --- |
| Comparison of two expressions | `speed * 2 >= limit` |
| A `bool` variable on its own | `enabled`, `!enabled`, `flags[2]` |
| Change over time (section 6.4) | `increase(energy)` |
| Text equality (section 6.5) | `tag == "run"` |
| Substring check (section 6.5) | `contains(tag, "run")` |
| No condition | `dontcare` |

### 6.1 Comparisons

The comparison operators are `==`, `>`, `<`, `>=` and `<=`. There is no `!=`;
write `!a == b` instead.

In a **scenario** a comparison is simply true or false. `==` is exact, with no
tolerance, so on `real` values prefer `>=` and `<=`.

In an **expectation** a comparison that holds scores 1.0. One that does not
hold scores less the further the two sides are apart:

```text
score = 1 / (1 + violation)
```

| Operator | Violation when the comparison does not hold |
| --- | --- |
| `a == b` | `|a - b|` |
| `a >= b` | `b - a` |
| `a <= b` | `a - b` |
| `a > b` | `(b - a) + 1` |
| `a < b` | `(a - b) + 1` |

The extra 1 on the strict operators means that `a > b` scores 0.5, not 1.0,
when `a` equals `b`.

Because the violation is measured in the units of the variables, an
expectation over values in the thousands falls off much faster than one over
values between 0 and 1. Have the host scale its inputs when this matters.

### 6.2 Expressions

Each side of a comparison is an arithmetic expression made of numbers, `real`
and `int` variables, elements of `real` and `int` arrays (`name[3]`, with a
literal index), and the operators `+`, `-`, `*` and `/`.

- Division by zero yields 0.
- There are no parentheses and operators do not follow the usual precedence.
  Keep each expression to one kind of operator, and have the host compute
  anything more elaborate and pass the result as an input.
- `bool` and `char` values cannot take part in arithmetic.

### 6.3 Boolean conditions

A `bool` variable, or an element of a `bool` array, is a condition by itself:
it holds when the value is true. In an expectation it scores 1.0 when true and
0.0 when false.

```text
agent_lateral < 0.0 -> left : 1
low_battery && speed > 0.5 -> !boost : 3
```

Two `bool` values may also be compared with each other, but a `bool` cannot be
compared with a number.

### 6.4 `increase` and `decrease`

`increase(x)` and `decrease(x)` talk about how a single `real` or `int`
variable changes, with no need to name a target value:

```text
dontcare -> increase(energy) : 4
latency > 200 -> decrease(retries) : 2
```

In an **expectation**, the score of `increase(x)` is from 0.0 to 1.0 and is
mostly a comparison with the rest of the population: the individuals with the
highest `x` in the current step score the most. A small part of it comes from
the individual's own trend of `x` over the steps of the current generation.
`decrease(x)` is the mirror image. These conditions never produce a negative
score by themselves: an individual that does badly simply earns nothing. They
yield no score until the variable has been observed twice.

A negative credit turns them into a penalty. This rule punishes whoever lets
`lost_parts` grow the most:

```text
dontcare -> increase(lost_parts) : -1000
```

In a **scenario**, `increase(x)` holds when `x` rose since the previous step
and `decrease(x)` when it fell.

`increase` and `decrease` are the usual way to state an open-ended objective
("as much as possible", "as little as possible").

### 6.5 Text

`char` variables and `char` arrays can be compared with text:

```text
mode == 'A' -> speed <= 0.2 : 1
tag == "run" -> action : 1
contains(tag, "err") -> dontcare : -5
contains(tag[0:3], "run") -> action : 2
```

- `==` is the only comparison for text. It is exact.
- `contains(a, b)` holds when `b` occurs somewhere inside `a`.
- `name[i]` is the single character at index `i`.
- `name[start:end]` is the slice from index `start` up to, but not including,
  `end`. Indices are literals.
- A `char` array is read as text up to its first zero byte.

Text conditions are all or nothing: they score 1.0 or 0.0, with no partial
credit.

### 6.6 Combining conditions

| Form | In a scenario | In an expectation |
| --- | --- | --- |
| `a && b` | both hold | the lower of the two scores |
| `a \|\| b` | either holds | the higher of the two scores |
| `!a` | `a` does not hold | `1 - score of a` |

```text
dontcare -> x1 >= -3.0 && x1 <= 12.1 : 10
```

There are no parentheses to group conditions. When a rule needs both `&&` and
`||`, split it into several rules instead.

## 7. How a program runs

The host application drives the program in steps:

1. It sets the input values of each individual in the population.
2. It runs one step. Every individual produces its outputs.
3. The rules are evaluated for each individual against its own inputs and
   outputs, and the resulting credit is added to that individual's total.
4. The host reads the outputs, acts on them, and measures the result, which
   becomes the input of the next step.

After a number of steps the host ends the generation: the individuals with the
most accumulated credit are kept and varied to form the next population, and
the accumulated credit starts again.

So a rule never changes an output directly. It only says how good an output
was, and selection does the rest. Two consequences are worth keeping in mind:

- **Rules can only judge what they can see.** If the quality of a decision
  shows only later, or only in the outside world, the host must measure it and
  feed it back as an input (see `result` and `energy` in the examples below).
- **Credit sizes are relative.** Only the ratio between the credits of
  different rules matters. A rule with credit 1000 dominates one with credit
  10.

## 8. Writing rules

### 8.1 Optimising a measured result

The host computes something from the outputs and reports it back. The program
is asked only to make it grow:

```text
input
  result real
output
  x1 real (-3.0, 12.1)
  x2 real (4.1, 5.8)
rules
  dontcare -> increase(result) : 1
```

### 8.2 Reacting to situations

Each rule names a situation and the response wanted in it. Situations that are
good or bad in themselves use `dontcare` as the expectation.

```text
input
  energy            real
  wall_forward      real   /* -1.0: no wall in range, otherwise distance */
  agent_forward     real   /* -1.0: no target, otherwise distance ahead */
  agent_lateral     real   /* below 0.0: target on the left, above: on the right */
  agent_target_type real   /* -1.0 none, 0.0 energy, 1.0 agent */
  touch_sensor      real   /* -1.0 nothing, 0.0 agent, 2.0 wall, 3.0 energy */
output
  forward bool
  left    bool
  right   bool
rules
  agent_target_type == 0.0 && agent_lateral < 0.0   -> left    : 1
  agent_target_type == 0.0 && agent_lateral > 0.0   -> right   : 1
  agent_target_type == 0.0 && agent_forward >= 0.0  -> forward : 1
  wall_forward >= 0.0 -> forward : -1
  touch_sensor == 0.0 -> dontcare : -2
  touch_sensor == 2.0 -> dontcare : -2
  touch_sensor == 3.0 -> dontcare : 2
  dontcare -> increase(energy) : 4
```

The first rules are hints that shape behaviour early; the last one is the real
objective and carries the largest credit.

### 8.3 Correctness first, cost second

For behaviour that can be tested, the host runs the candidate's output against
a set of tests and reports a normalised score. A second rule starts to reward
efficiency only once correctness is high:

```text
input
  correctness_score real (0.0, 1.0)      /* from the host's tests */
  cpu_cycles        real (0.0, 1000000)  /* measured by the host */
output
  parameter real (0.0, 1.0)
rules
  dontcare -> increase(correctness_score) : 1000
  correctness_score > 0.9 -> decrease(cpu_cycles) : 50
```

### 8.4 Choosing among alternatives

An `int` output with a range selects one of several actions; the host carries
it out and reports what it cost:

```text
input
  is_translation  bool
  last_latency_ms real (0.0, 60000)
  last_cost_units real (0.0, 1000000)
  last_success    real (0.0, 1.0)
output
  action_id int (0, 16)
rules
  dontcare -> increase(last_success) : 500
  is_translation -> decrease(last_latency_ms) : 100
  is_translation -> decrease(last_cost_units) : 50
```

### 8.5 Guarding against shortcuts

Evolution finds whatever earns credit, including ways the author did not
intend. A few habits help:

- State limits as rules with a strong negative credit, next to the rules that
  state the objective:

  ```text
  readability < 0.7 -> dontcare : -500
  ```

- Reward the outcome the host measures, not a stand-in that is easier to
  inflate.
- Have the host vary the cases it presents, so that a rule rewards behaviour
  that holds in general and not on one fixed case.
- Have the host check every output before acting on it. A range on an output
  keeps the value inside limits, but it does not make the value sensible.

## 9. Quick reference

```text
program      := "input" declaration* [ "output" declaration* ] "rules" rule*

declaration  := name type [ "[" N "]" ] [ "(" min "," max ")" ]
              | "anon_context" type "[" N "]"          (input only)
type         := "real" | "number" | "int" | "bool" | "char"

rule         := clause "->" clause ":" credit

clause       := condition { ("&&" | "||") condition }
condition    := [ "!" ] ( expression compare expression
                        | bool_variable
                        | text compare_eq text
                        | "contains" "(" text "," text ")"
                        | "increase" "(" variable ")"
                        | "decrease" "(" variable ")" )
              | "dontcare"

compare      := "==" | ">" | "<" | ">=" | "<="
expression   := term { ("+" | "-" | "*" | "/") term }
term         := number | variable | variable "[" index "]"
text         := "\"...\"" | "'c'" | char_variable
              | char_array | char_array "[" index "]"
              | char_array "[" start ":" end "]"
```

Things the language does not have: `!=`, parentheses in expressions or
clauses, operator precedence, exponent notation in numbers, variables local to
the rules, and ranges on `bool` or `char`.
