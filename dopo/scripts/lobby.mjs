// Fails when the netplay lobby is down; asking it also keeps the Supabase project awake.
import lobby from '../supabase/lobby.json' with { type: 'json' };

const response = await fetch(`https://${lobby.project}.supabase.co/functions/v1/lobby/list`, {
  signal: AbortSignal.timeout(30000),
});
const body = await response.text();
if (!response.ok) throw new Error(`lobby answered ${response.status}: ${body}`);
const rooms = JSON.parse(body);
if (!Array.isArray(rooms)) throw new Error(`not a room list: ${body}`);
console.log(`lobby online, ${rooms.length} rooms`);
