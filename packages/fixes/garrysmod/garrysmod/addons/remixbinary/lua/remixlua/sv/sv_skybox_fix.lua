if not SERVER then return end

-- Overrides "painted" shader-based skybox to prevent Remix from rasterizing

local BLACKLISTED_MAPS = {
	["gm_construct"] = true,
	["gm_construct_rtx"] = true,
	["gm_flatgrass"] = true,
}
local PAINTED, PLAIN = "painted", "sky_day01_01"

-- In a start without the game's shaders nothing draws GMod's own sky shader, on any map. The guard has no such function
-- then: it could not set up the switch, or an earlier start could not and left a note, which it may have taken back since.
local function refused()
	return nlengineguard and not nlengineguard.SourceShadersV1
end
local function sourceDraws()
	return nlengineguard and nlengineguard.SourceShadersV1 and nlengineguard.SourceShadersV1() == true or false
end
local function swap(from, to)
	if GetConVar("sv_skyname"):GetString() ~= from then return false end
	RunConsoleCommand("sv_skyname", to)
	return true
end

hook.Add("PlayerInitialSpawn", "RTX_SkyboxFix", function(ply)
	if BLACKLISTED_MAPS[game.GetMap()] and not refused() then return end
	if sourceDraws() or not swap(PAINTED, PLAIN) then return end
	-- Source paints the sky as the map asks. Only a map whose sky was replaced looks at the renderer.
	if timer.Exists("RTX_SkyboxFix") or not (nlengineguard and nlengineguard.SourceShadersV1) then return end
	local source = false
	timer.Create("RTX_SkyboxFix", 1, 0, function()
		local now = sourceDraws()
		if now == source then return end
		source = now
		-- A sky chosen by hand or by a sky file since then stays.
		if now then swap(PLAIN, PAINTED) else swap(PAINTED, PLAIN) end
	end)
end)
