# helpdesk-queue-cpp

A help desk ticket system for a university IT desk, built on my own queue and stack classes
(no `std::queue` or `std::stack`). Tickets are served in arrival order from a circular-array queue,
and every add, serve and cancel is pushed on a stack so `undo` can reverse it. It also supports
search, cancel from the middle of the line, saving and loading a day of tickets as CSV, and a
simulation of one day with one and two agents.

## Project layout

```
helpdesk-queue-cpp/
├── src/
│   └── main.cpp             the whole program (Ticket, TicketQueue, ActionStack, HelpDesk, commands, tests)
├── data/
│   └── sample_day.csv       a sample day of 40 tickets
└── README.md
```

## Build and run

From the project root:

Start program with an empty queue:
```
g++ -std=c++17 -O2 src/main.cpp -o helpdesk
./helpdesk
```

Automatically loading the sample day:
```
g++ -std=c++17 -O2 src/main.cpp -o helpdesk
./helpdesk data/sample_day.csv
```

## Class design

| Class | What it does |
|---|---|
| `Ticket` | One request: id, student name, category, minutes needed (and the arrival minute, used by the simulation). Can be built from one CSV row. |
| `TicketQueue` | My own queue: a circular array that doubles when full. Position 0 is the front. Besides `enqueue` and `dequeue` it has `removeAt` and `insertAt`, which cancel and undo need. |
| `ActionStack` | My own stack: a dynamic array of `Action` (type, ticket, old position). |
| `HelpDesk` | Holds one `TicketQueue` (the waiting line), one `ActionStack` (the history) and implements every command. |

### Which operation uses the queue and which uses the stack

| Command | Queue | Stack |
|---|---|---|
| `add` | `enqueue` at the rear, O(1) | push an `A` action |
| `serve` | `dequeue` from the front, O(1) | push an `S` action with the ticket |
| `print`, `search` | read the line from front to rear, O(n) | not used |
| `cancel` | `removeAt(position)`, the others keep their order, O(n) | push a `C` action with the old position |
| `undo` | reverses the action (below) | `pop` |

`undo` reverses the action it pops:

* **A (add):** removes that ticket from the queue and gives its id back.
* **S (serve):** `insertAt(0, ticket)`, so the ticket is first in line again.
* **C (cancel):** `insertAt(old position, ticket)`, so the ticket returns to its old place.

The stack is last in, first out, so the queue is always in exactly the state the popped action left
it in. That is why several undos in a row restore any earlier queue.

## Commands

| Command | What it does |
|---|---|
| `add NAME \| CATEGORY \| MINUTES` | Adds a ticket at the rear with the next id. |
| `serve` | Serves the front ticket and records it as served. |
| `print` | Lists the waiting tickets from front to rear, with the total waiting minutes. |
| `search id N` | Prints the position in the line and the estimated wait (the minutes of all tickets in front). |
| `search name TEXT` | Same, for every waiting ticket whose student name contains TEXT (any letter case). |
| `cancel ID` | Removes a ticket from anywhere in the line. The order of the others does not change. |
| `undo` | Reverses the last add, serve or cancel. |
| `load FILE` | Appends the tickets of a CSV file to the queue. Clears the undo history. |
| `save FILE` | Writes the waiting tickets to a CSV file. |
| `simulate FILE` | Simulates the day in FILE with 1 and with 2 agents. |
| `test` | Runs the checks for milestones M1-M4 (below). |
| `help`, `quit` | Shows the commands, exits. |

`load` clears the undo history because loaded tickets are not agent actions, and the positions stored
on the stack could otherwise point to the wrong place.

### CSV format

```
arrival_minute,student_name,category,minutes_needed
9,Maria Wei,Printer,18
24,James Wei,Wi-Fi,11
```

`save` writes this same format, so the queue saved at closing time can be loaded the next day.
The header line and any bad line are skipped and counted when loading.

## Sample session

### Manual ticket creation
![Sample session - adding tickets manually](media/sample.png)

### Ticket file loading
![Sample session - loading tickets file](media/sample_loadfile.png)

## Tests

The `test` command checks each milestone and prints `[PASS]` or `[FAIL]` for every check:

| Milestone | What is checked |
|---|---|
| M1: data structures | Queue and stack when empty, with one element and full (wrap-around and growth), `removeAt` and `insertAt` at the front, middle and rear, waiting minutes, stack order after 100 pushes. |
| M2: commands | `cancel` at the front, middle and rear leaves the order of the others unchanged, `serve`, cancel of a missing id. |
| M3: undo and files | Undo of add, serve and cancel; three undos in a row restore the earlier queue exactly; save then load gives the same queue. |
| M4: simulation | A hand-computed day: waits 0, 10, 15 with one agent and 0, 0, 5 with two. |

## M4: the simulation

`simulate data/sample_day.csv` runs the 40 tickets of the sample day minute by minute. Tickets join the
`TicketQueue` at their arrival minute and every free agent takes the front ticket. The wait of a ticket
is the time from its arrival to the start of service.

| Agents | Average wait | Longest wait | Last ticket done | Explanation |
|---|---|---|---|---|
| 1 | 64.2 min | 133 min | minute 545 | The tickets bring 536 minutes of work in the 400 minutes they take to arrive, more than one agent can do, so the line keeps growing and the desk finishes long after the last arrival |
| 2 | 0.6 min | 8 min | minute 421 | Two agents can do twice the work, so nearly every ticket is served on arrival and the desk closes about two hours earlier |

The sample day was generated with a fixed seed, so the numbers repeat.
