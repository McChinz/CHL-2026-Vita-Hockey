# Player looks

`looks.txt` in this folder lets you set how any player looks. It's for making real players look more like themselves: the right eye colour, hair, beard and build.

The game gives every player a look from his name, so he always looks the same. Eye colour follows his skin tone and hair colour the way it tends to in real people. A line here changes whatever you list and leaves the rest as it was.

## The format

Write one player per line: his name exactly as the game shows it, then `|key=value` for each thing to set. Lines starting with `#` are notes and are ignored.

```
Connor McDavid|eyes=almond|eyecolour=blue|hair=short|haircolour=brown|structure=chiseled
Brad Marchand|expression=smirk
```

| Key | Values (by name, or by number counting from 1) |
|---|---|
| `skin` | 1 to 6 (light to dark) |
| `face` | CLASSIC, RUGGED, YOUNG, BEARDED, VETERAN, GOATEE, MOUSTACHE, CHINSTRAP, FRECKLED |
| `hair` | SHORT, BUZZ, BALD, FLOW, CURLY, LONG, DREADS, BRAIDS |
| `haircolour` | BLACK, DARK BROWN, BROWN, DARK BLONDE, BLONDE, RED |
| `brows` | STRAIGHT, ARCHED, THIN, BUSHY, ANGLED, HEAVY, SOFT |
| `structure` | AVERAGE, SQUARE, NARROW, ROUND, LONG, BROAD, CHISELED |
| `expression` | NEUTRAL, SMILE, SMIRK, FOCUSED, SCOWL, RELAXED |
| `eyes` | ALMOND, ROUND, NARROW, HOODED, DEEP-SET, UPTURNED, DOWNTURNED |
| `eyecolour` | BROWN, DARK BROWN, HAZEL, GREEN, BLUE, GREY, AMBER |

## Two places it can go

- **Here:** `assets/looks/looks.txt` is packed into the game when it's built.
- **On the memory card:** `ux0:data/GoalieSimNative/looks.txt` is read too, with no rebuild. Its lines win.

## Where looks apply

Looks apply everywhere the player appears: Quick Play, Franchise, Be a Pro teammates and opponents, and his Ultimate Team card. Your own Be a Pro player keeps the look you made in the creator.
