# writes the date of the build (UTC) into OUTPUT
string(TIMESTAMP now "%Y-%m-%dT%H:%M:%SZ" UTC)
file(WRITE "${OUTPUT}" "${now}\n")
