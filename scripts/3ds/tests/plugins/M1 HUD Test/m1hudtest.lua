-- Marathon 1 native HUD, phase 3 (docs/3ds/M1_HUD.md). Each SELECT press (toggle_map, swallowed so the map stays
-- closed) runs the next step; scripts/3ds/tests/input/34-m1-hud-states.txt presses SELECT, waits and captures.
-- The steps are idempotent setups, so a missed or doubled press shows up as a wrong capture, not a crash.
-- Lua restarts with every level: the "level change" step goes to level 1, where the player dies 5 s in.
Triggers = {}

local p
local function give(item, n) p.items[item] = n end
local function select(w) p.weapons[w]:select() end

local steps = {
  { "energy 75",           function() p.energy = 75 end },
  { "energy 1x full",      function() p.energy = 150 end },
  { "energy 2x half",      function() p.energy = 225 end },
  { "energy 3x full",      function() p.energy = 450 end },
  { "energy low 5",        function() p.energy = 5 end },
  { "oxygen half",         function() p.energy = 150; p.oxygen = 5400 end },
  { "oxygen low",          function() p.oxygen = 300 end },
  { "two magnums",         function() p.oxygen = 10800; give("pistol", 2); give("pistol ammo", 4); select("pistol") end },
  { "magnum fired",        function() end },   -- the input script fires between these two captures
  { "fusion pistol",       function() give("fusion pistol", 1); give("fusion pistol ammo", 2); select("fusion pistol") end },
  { "assault rifle",       function() give("assault rifle", 1); give("assault rifle ammo", 3); give("assault rifle grenades", 2); select("assault rifle") end },
  { "missile launcher",    function() give("missile launcher", 1); give("missile launcher ammo", 2); select("missile launcher") end },
  { "flamethrower",        function() give("flamethrower", 1); give("flamethrower ammo", 2); select("flamethrower") end },
  { "alien weapon",        function() give("alien weapon", 1); give("alien weapon ammo", 1); select("alien weapon") end },
  { "powerups",            function() give("invisibility", 1); give("infravision", 1); give("oxygen", 2) end },
  { "sensor blips",        function() end },   -- the level's own monsters (M2's monster mnemonics are invalid in M1)
  { "terminal",            function() p:activate_terminal(0) end },
  { "level change",        function() p:teleport_to_level(1) end },
}

local step = 0
local quiet = 0
local mortal = false   -- the player is kept invincible (monsters would drain the shield the steps set), except on level 1
local ticks = 0

function Triggers.idle()
  p = Players[0]
  ticks = ticks + 1
  -- On level 1 (where "level change" lands; Lua restarts there): death 5 s in, for the respawn indicator. On a timer:
  -- SELECT presses right after a level load were not seen (phase 3, run states-3).
  if Level.index == 1 then
    if ticks == 150 then
      mortal = true
      p.invincibility_duration = 0
      p:damage(1000)
      p:print("M1 HUD Test: death")
    end
    if mortal then return end
  end
  if not mortal then p.invincibility_duration = 300 end
  if quiet > 0 then quiet = quiet - 1 end
  if p.action_flags.toggle_map then
    p.action_flags.toggle_map = false
    if quiet == 0 then
      quiet = 20
      step = step + 1
      local s = steps[step]
      if s then
        p:print("M1 HUD Test step " .. step .. ": " .. s[1])
        s[2]()
      else
        p:print("M1 HUD Test: no more steps")
      end
    end
  end
end
