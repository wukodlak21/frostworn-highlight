-- Frostworn Highlight (server part): "!hl ring" / "!hl off".
-- Sends a client-only fake aura (SMSG_AURA_UPDATE) to the player who asked, so the Highlight addon / DLL can draw
-- the ring. The server never applies an aura: nobody else sees it, it has no effect on the game.
local OP, SLOT, SPELL = 0x496, 230, 62398   -- hidden visual spell (no buff icon); the size is chosen by the addon
local sel = {}      -- [guidLow] = true while the ring is on
local timer = {}    -- [guidLow] = true while the refresh timer runs (one per player, never stacked)
local lastCmd = {}  -- [guidLow] = os.time() of last command (anti-spam)

local function send(p, spell)
    local low = p:GetGUIDLow()
    local bytes, mask, v = {}, 0, low
    for i = 0, 3 do
        local b = v % 256
        v = math.floor(v / 256)
        if b ~= 0 then mask = mask + 2 ^ i; bytes[#bytes + 1] = b end
    end
    local pk = CreatePacket(OP, 32)
    pk:WriteUByte(math.floor(mask))
    for _, b in ipairs(bytes) do pk:WriteUByte(b) end
    pk:WriteUByte(SLOT)
    pk:WriteULong(spell)
    if spell ~= 0 then
        pk:WriteUByte(0x19)   -- effect 0 + caster is target + positive
        pk:WriteUByte(80)     -- level
        pk:WriteUByte(1)      -- stack
    end
    p:SendPacket(pk)
end

local function apply(p) send(p, 0); send(p, SPELL) end
local function say(p, m) p:SendBroadcastMessage("|cff66CCFF[Highlight]|r " .. m) end

-- the game re-sends auras on some events (map change, resurrection...): refresh every 5 s while it is on
local function startTimer(p)
    local g = p:GetGUIDLow()
    if timer[g] then return end
    timer[g] = true
    p:RegisterEvent(function(eid, _, _, pl)
        local k = pl:GetGUIDLow()
        if sel[k] then apply(pl) else timer[k] = nil; pl:RemoveEventById(eid) end
    end, 5000, 0)
end

-- the server treats "!hl" as a command (it never arrives as chat), so we catch it in event 42
RegisterPlayerEvent(42, function(_, p, command)
    if not p then return end
    local cmd = string.lower(command):match("^hl%s*(%S*)%s*$")
    if not cmd then return end
    local g = p:GetGUIDLow()
    local now = os.time()
    if lastCmd[g] == now and cmd ~= "off" then return false end
    lastCmd[g] = now
    if cmd == "off" then
        sel[g] = nil; send(p, 0)
    elseif cmd == "ring" then
        sel[g] = true; apply(p); startTimer(p)
    else
        say(p, "Use the Highlight page in Esc > Video, or /hl")
    end
    return false
end)

RegisterPlayerEvent(28, function(_, p)   -- map change: send again
    if sel[p:GetGUIDLow()] then p:RegisterEvent(function(_, _, _, pl) apply(pl) end, 3000, 1) end
end)
RegisterPlayerEvent(4, function(_, p)    -- logout: forget
    local g = p:GetGUIDLow(); sel[g] = nil; timer[g] = nil; lastCmd[g] = nil
end)
print("[Highlight] loaded: !hl ring / !hl off")
