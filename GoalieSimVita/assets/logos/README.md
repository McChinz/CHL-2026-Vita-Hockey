# Your own team logos

Put a PNG in this folder named after a team's key, for example `TOR.png`. That picture then replaces the team's logo on its jerseys (skaters and goalies) and at centre ice when the team is at home.

## Two places it can go

1. **Here, in `assets/logos/`.** The picture is packed into the game when GitHub Actions builds the VPK. From an iPhone: in the GitHub app or on github.com, open this folder, choose **Add file → Upload files**, then commit. The next build carries your logos.
2. **On the Vita's memory card,** at `ux0:data/GoalieSimNative/logos/`. Copy the PNGs there with VitaShell (over FTP or USB), then restart the game. No rebuild is needed. A logo here wins over one of the same name packed into the game.

## Tips for the pictures

- **Format:** PNG, square or close to it, about 256×256 or bigger. Wider or taller pictures are fitted inside a square, keeping their shape.
- **Background:** make it transparent, so the jersey shows around the logo. Any opaque background shows up as a block on the shirt.
- **Size limit:** up to 4096×4096. Anything 8-bit or 16-bit works (colour, greyscale, palette), as long as it isn't interlaced. If a picture can't be read, the game skips it, notes why in its log, and keeps the built-in logo.
- **Names:** upper or lower case are both fine (`tor.png` works). Files that aren't PNGs are ignored.
- **Where it shows:** jerseys in games, centre ice, the scoreboard and team screens, every menu that shows a team's logo, the players on Ultimate Team cards and the menu heroes, and the crest in your Be a Pro apartment.

## Team keys: NHL

| File | Team |
|---|---|
| `BOS.png` | Boston Bruins |
| `BUF.png` | Buffalo Sabres |
| `DET.png` | Detroit Red Wings |
| `FLA.png` | Florida Panthers |
| `MTL.png` | Montreal Canadiens |
| `OTT.png` | Ottawa Senators |
| `TBL.png` | Tampa Bay Lightning |
| `TOR.png` | Toronto Maple Leafs |
| `CAR.png` | Carolina Hurricanes |
| `CBJ.png` | Columbus Blue Jackets |
| `NJD.png` | New Jersey Devils |
| `NYI.png` | New York Islanders |
| `NYR.png` | New York Rangers |
| `PHI.png` | Philadelphia Flyers |
| `PIT.png` | Pittsburgh Penguins |
| `WSH.png` | Washington Capitals |
| `CHI.png` | Chicago Blackhawks |
| `COL.png` | Colorado Avalanche |
| `DAL.png` | Dallas Stars |
| `MIN.png` | Minnesota Wild |
| `NSH.png` | Nashville Predators |
| `STL.png` | St. Louis Blues |
| `UTA.png` | Utah Mammoth |
| `WPG.png` | Winnipeg Jets |
| `ANA.png` | Anaheim Ducks |
| `CGY.png` | Calgary Flames |
| `EDM.png` | Edmonton Oilers |
| `LAK.png` | Los Angeles Kings |
| `SJS.png` | San Jose Sharks |
| `SEA.png` | Seattle Kraken |
| `VAN.png` | Vancouver Canucks |
| `VGK.png` | Vegas Golden Knights |

## Team keys: AHL

| File | Team |
|---|---|
| `PRO.png` | Providence Bruins |
| `ROC.png` | Rochester Americans |
| `GR.png` | Grand Rapids Griffins |
| `CLT.png` | Charlotte Checkers |
| `LAV.png` | Laval Rocket |
| `BEL.png` | Belleville Senators |
| `SYR.png` | Syracuse Crunch |
| `TRM.png` | Toronto Marlies |
| `CHW.png` | Chicago Wolves |
| `CLE.png` | Cleveland Monsters |
| `UTI.png` | Utica Comets |
| `HAM.png` | Hamilton Hammers |
| `HFD.png` | Hartford Wolf Pack |
| `LV.png` | Lehigh Valley Phantoms |
| `WBS.png` | Wilkes-Barre/Scranton Penguins |
| `HER.png` | Hershey Bears |
| `RFD.png` | Rockford IceHogs |
| `COE.png` | Loveland Colorado Eagles |
| `TEX.png` | Cedar Park Texas Stars |
| `IOW.png` | Des Moines Iowa Wild |
| `MIL.png` | Milwaukee Admirals |
| `SPR.png` | Springfield Thunderbirds |
| `TUC.png` | Tucson Roadrunners |
| `MB.png` | Winnipeg Manitoba Moose |
| `SDG.png` | San Diego Gulls |
| `CGW.png` | Calgary Wranglers |
| `BAK.png` | Bakersfield Condors |
| `ONT.png` | Ontario Reign |
| `SJB.png` | San Jose Barracuda |
| `CV.png` | Palm Desert Coachella Valley Firebirds |
| `ABB.png` | Abbotsford Canucks |
| `HSK.png` | Henderson Silver Knights |
