# Tests

`tests/run.sh` builds the rules for this computer and tests them: the maths, the boards and nets, goals,
skating, shots, poke checks, saves, and 180 whole games. It needs only a C compiler.

`tests/run.sh balance [games]` also plays full 1-on-1 games with Bit Rink's own test player on your side and
prints the scores. Set beside the same table from Bit Rink's engine (`GameEngine.swift` at `86d334d`, 1,500
games a level, built on Linux; the C rules, 3,000 games a level; 2027-01-01):

| Level | Engine | Won | Lost | Tied | Goals a game | Shots a game | Draws won |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Rookie | Bit Rink | 86.0% | 11.3% | 2.7% | 3.67 to 1.27 | 3.7 to 1.3 | 59% |
| | This one | 89.3% | 8.9% | 1.8% | 4.15 to 1.34 | 4.1 to 1.3 | 62% |
| Pro | Bit Rink | 30.6% | 34.9% | 34.5% | 0.70 to 0.65 | 7.6 to 8.8 | 26% |
| | This one | 35.1% | 34.2% | 30.6% | 0.62 to 0.61 | 6.9 to 9.3 | 29% |
| Legend | Bit Rink | 14.2% | 61.9% | 23.9% | 0.55 to 1.26 | 7.9 to 16.7 | 12% |
| | This one | 18.0% | 62.2% | 19.8% | 0.49 to 1.23 | 6.0 to 17.7 | 15% |

Not in the C rules yet: 2-on-2, passing, pulling the goalie, the shootout after a tied overtime, broken
sticks, and the puck leaving the ice (broken glass, over the boards).
