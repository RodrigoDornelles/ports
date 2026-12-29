## games: the web build's game pages, from a published games.json.
##
## usage: games --games <games.json> --url <its url> --template <game.html> --midi <midi.json url> --output <dir>
##
## Every game of --games ({"title", "url", "banner", "tags"}, url and banner
## relative to the games.json, published at --url) gets <output>/<id>.html,
## the mustache --template with {{id}}, {{title}}, {{content}} (the game's
## URL), {{banner}} (the banner's URL) and {{midi}} (--midi); the id is the archive's name up to
## its first '_' or '.', spaces dropped (StreetChaves_1.5A.rar: streetchaves.html,
## Zombie Cavalera.nes: zombiecavalera.html); spaces in URLs become %20. The index's
## list goes to <output>/games.json: id, title, content and banner URLs and
## the tags. Outputs are only rewritten on change.

import std/[json, os, parseopt, strutils]
import mustache

proc fail(message: string) {.noreturn.} =
  stderr.writeLine "games: ", message
  quit QuitFailure

proc writeChanged(path, text: string) =
  if not fileExists(path) or readFile(path) != text:
    writeFile(path, text)

proc gameId(url: string): string =
  let (_, name, _) = splitFile(url)
  result = name.split({'_', '.'})[0].toLowerAscii.replace(" ", "")
  if result == "" or not result.allCharsInSet({'a'..'z', '0'..'9', '-'}):
    fail "url '" & url & "' makes no page name"

const usage = "usage: games --games <games.json> --url <its url> --template <game.html> --midi <midi.json url> --output <dir>"

proc main() =
  var gamesPath, url, templatePath, midi, output: string
  for kind, key, value in getopt(longNoVal = @["help"]):
    if kind != cmdLongOption: fail "unexpected argument '" & key & "'"
    case key
    of "games": gamesPath = value
    of "url": url = value
    of "template": templatePath = value
    of "midi": midi = value
    of "output": output = value
    of "help":
      echo usage
      quit QuitSuccess
    else: fail "unknown option --" & key
  if gamesPath == "" or url == "" or templatePath == "" or output == "":
    fail usage
  let base = url[0 .. url.rfind('/')]

  let games = try: parseFile(gamesPath)
              except CatchableError as e: fail gamesPath & ": " & e.msg
  if games.kind != JArray: fail gamesPath & ": not a list of games"
  let page = readFile(templatePath)
  createDir(output)

  var index = newJArray()
  var seen: seq[string]
  for i, game in games.elems:
    if game.kind != JObject or game{"title"}.getStr == "" or game{"url"}.getStr == "":
      fail gamesPath & ": game " & $i & " needs a title and a url"
    let id = gameId(game["url"].getStr)
    if id in seen: fail gamesPath & ": two games make " & id & ".html"
    seen.add id
    let title = game["title"].getStr
    let content = base & game["url"].getStr.replace(" ", "%20")
    let banner = if game{"banner"}.getStr == "": "" else: base & game["banner"].getStr.replace(" ", "%20")

    let values = newContext()
    values["id"] = id
    values["title"] = title
    values["content"] = content
    values["banner"] = banner
    values["midi"] = midi
    writeChanged(output / id & ".html", render(page, values))

    var tags = newJArray()
    for tag in game{"tags"}.getElems:
      tags.add newJString(tag.getStr)
    index.add %*{"id": id, "title": title, "content": content, "banner": banner, "tags": tags}

  var text = "[\n"
  for i, entry in index.elems:
    text.add "  " & $entry & (if i < index.len - 1: ",\n" else: "\n")
  text.add "]\n"
  writeChanged(output / "games.json", text)

main()
