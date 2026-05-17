# AsmLang - Language Reference

## Startup
```
asmlang myprogram.al
```

---

## Variables
```
var x 42
var name "Hello"
set x 100
set name "World"
```

---

## Output and Input
```
print x
print "Text"
print "Hello" name
nl
input result "Enter a number: "
```

---

## Arithmetic
```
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
```
if x == 10
print "Ten"
elif x > 5
print "More than five"
else
print "Something else"
endif
```
Operators: `== != > < >= <=`

---

## Loops
```
while i < 10
print i
inc i
endwhile

for n 1 to 10
print n
endfor

for n 10 to 1
print n
endfor

for each item in mylist
print item
endfor
```

---

## Lists
```
var nums [ 1 2 3 4 5 ]
var words [ "apple" "banana" "pear" ]

list.add nums 6
list.get val nums 0
list.set nums 0 99
list.len size nums
list.print nums
```

---

## Strings
```
str.len n mystr
str.upper mystr
str.lower mystr
str.concat result "Hello " "World"
num.tostr s 42
str.tonum n "42"
```

---

## Stack
```
push x
push 100
pop y
```

---

## Functions
```
func my_func
print "Function called!"
var local_var 42
print local_var
end

call my_func
```

---

## Dialogs
```
msgbox "Message" "Title"
msgbox.yesno "Are you sure?" result "Question"
if result == 1
print "Clicked Yes"
endif
```

---

## GUI — Windows
```
window "Title" 400 300

label id "Text" x y width height
edit id x y width height
edit id x y width height default "tooltip"
button id "Text" x y width height onclick function_name

widget.text id "New Text"
widget.gettext variable id
widget.show id
widget.hide id

window.run
```

---

## Other
```
; This is a comment
exit 0
exit 1
```

---

## Complete program example
```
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
