# AsmLang - Language Reference
This is how AI sees my programming language
![AsmLang Screenshot](https://drive.google.com/uc?export=view&id=1oEGlIvBB-P-xWsJRIr6hAvjcVDAx6RMs)
A lightweight scripting language with variables, loops, functions, GUI, and dialogs.

---

## Startup

Run an AsmLang program:

```bash
asmlang myprogram.al
```

---

## Variables

Create and modify variables:

```asm
var x 42
var name "Hello"

set x 100
set name "World"
```

---

## Output & Input

Display text and get user input:

```asm
print x
print "Text"
print "Hello" name

nl

input result "Enter a number: "
```

### Commands

| Command | Description |
|----------|-------------|
| `print` | Print text or variables |
| `nl` | Print a new line |
| `input` | Read user input |

---

## Arithmetic

Basic math operations:

```asm
add x 5 ; x = x + 5
sub x 3 ; x = x - 3
mul x 2 ; x = x * 2
div x 4 ; x = x / 4
mod x 3 ; x = x % 3

inc x ; x++
dec x ; x--
```

---

## Conditions

Conditional branching:

```asm
if x == 10
    print "Ten"

elif x > 5
    print "More than five"

else
    print "Something else"
endif
```

### Supported Operators

| Operator | Meaning |
|----------|---------|
| `==` | Equal |
| `!=` | Not equal |
| `>` | Greater than |
| `<` | Less than |
| `>=` | Greater than or equal |
| `<=` | Less than or equal |

---

## Loops

### While Loop

```asm
while i < 10
    print i
    inc i
endwhile
```

### For Loop

Ascending:

```asm
for n 1 to 10
    print n
endfor
```

Descending:

```asm
for n 10 to 1
    print n
endfor
```

### Foreach Loop

```asm
for each item in mylist
    print item
endfor
```

---

## Lists

Create lists:

```asm
var nums [ 1 2 3 4 5 ]
var words [ "apple" "banana" "pear" ]
```

### List Operations

```asm
list.add nums 6
list.get val nums 0
list.set nums 0 99
list.len size nums
list.print nums
```

---

## Strings

String manipulation utilities:

```asm
str.len n mystr
str.upper mystr
str.lower mystr

str.concat result "Hello " "World"

num.tostr s 42
str.tonum n "42"
```

---

## Stack

Push and pop values:

```asm
push x
push 100

pop y
```

---

## Functions

Define a function:

```asm
func my_func
    print "Function called!"

    var local_var 42
    print local_var
end
```

Call a function:

```asm
call my_func
```

---

## Dialogs

Display message boxes:

```asm
msgbox "Message" "Title"
```

Yes/No dialog:

```asm
msgbox.yesno "Are you sure?" result "Question"

if result == 1
    print "Clicked Yes"
endif
```

---

## GUI — Windows

Create a window:

```asm
window "Title" 400 300
```

### Widgets

#### Label

```asm
label id "Text" x y width height
```

#### Edit Box

```asm
edit id x y width height
edit id x y width height default "tooltip"
```

#### Button

```asm
button id "Text" x y width height onclick function_name
```

---

### Widget Controls

```asm
widget.text id "New Text"
widget.gettext variable id

widget.show id
widget.hide id
```

Run the GUI:

```asm
window.run
```

---

## Other Commands

### Comments

```asm
; This is a comment
```

### Exit Program

```asm
exit 0 ; success
exit 1 ; error
```

---

## Complete Program Example

```asm
var score 0

input name "What's your name?"
print "Hello," name

var nums [ 10 20 30 40 50 ]

foreach n in nums
    add score n
endfor

print "Sum:" score

if score > 100
    msgbox "Large sum!" "Result"
else
    msgbox "Small sum." "Result"
endif
```

---

## Features

- Variables
- Conditions
- Loops
- Functions
- Lists
- String operations
- Stack support
- Dialogs
- GUI windows

---

AsmLang — simple scripting language with GUI support.
