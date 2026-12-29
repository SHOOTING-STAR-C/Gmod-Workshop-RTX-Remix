if not CLIENT then return end

local function FixupBlankMaterial(mat, filepath)
	local blankmat = Material("debug/particleerror")
	mat:SetTexture( "$basetexture", blankmat:GetTexture("$basetexture") )
end

local function FixupGUIMaterial(mat, filepath)
	local blankmat = Material("rtx/guiwhite")
	mat:SetTexture( "$basetexture", blankmat:GetTexture("$basetexture") )
end

-- Trying to fix these crash the game 
local bannedmaterials = {
	"materials/particle/warp3_warp_noz.vmt",
	"materials/particle/warp4_warp.vmt",
	"materials/particle/warp4_warp_noz.vmt",
	"materials/particle/warp5_warp.vmt",
	"materials/particle/warp5_explosion.vmt",
	"materials/particle/warp_ripple.vmt"
}
-- The file says whether a material has a texture. Opening all materials of the two folders to ask them (1,251 on a plain
-- install, of which 41 have none) loaded every texture in there, and the game keeps those until the map changes.
local function HasTexture(filepath)
	local text = file.Read(filepath, "GAME")
	if (not text) then return false end
	text = text:lower():gsub("//[^\n]*", "")
	-- What is not written like a material may load as something else: that one is asked.
	return text:find("^[%s\239\187\191]*\"?[%w_]+\"?%s*{") ~= nil and text:find("%$basetexture[\"'%s]") ~= nil
end
local function FixupMaterial(filepath)
	if (HasTexture(filepath)) then return end

	for k, v in pairs(bannedmaterials) do
		if (v == filepath) then 
			--print("[gmRTX - Material Fixup] - Skipping material " .. filepath)
			return 
		end
	end

	--print("[gmRTX - Material Fixup] - Fixing material " .. filepath)
	local mattrim = (filepath:sub(0, #"materials/") == "materials/") and filepath:sub(#"materials/"+1) or filepath
	local matname = mattrim:gsub(".vmt".."$", "");
	local mat = Material(matname)
	--print("[gmRTX - Material Fixup] - (Shader: " .. mat:GetShader() .. ")")
	--print("[gmRTX - Material Fixup] - (Texture: " .. mat:GetString("$basetexture") .. ")")

	--coroutine.wait( 0.01 )
	if (mat:IsError()) then
		print("[gmRTX - Material Fixup] - This texture loaded as an error? Trying to fix anyways but this shouldn't happen.")
	end
	
	if (mat:GetString("$basetexture") == nil) then
		FixupBlankMaterial(mat, filepath)
	end
end

local function MaterialFixupInSubDir(dir)
	--print("[gmRTX - Material Fixup] - Fixing materials in " .. dir)

	local allfiles, _ = file.Find( dir .. "*.vmt", "GAME" )
	for k, v in pairs(allfiles) do
		FixupMaterial(dir .. v)
	end
end

local function MaterialFixupInDir(dir) 
	
	print("[gmRTX - Material Fixup] - Starting root material fixup in " .. dir)
	local _, allfolders = file.Find( dir .. "*" , "GAME" )
	MaterialFixupInSubDir(dir)
	for k, v in pairs(allfolders) do
		MaterialFixupInSubDir(dir .. v .. "/")
	end
end

-- Source shows all of these as they were made.
local function MaterialFixups()
	if (NativeLoaderRasterActive == true) then return end
	MaterialFixupInDir("materials/particle/")
	MaterialFixupInDir("materials/effects/")
end

local function GUIFixups()
	if (NativeLoaderRasterActive == true) then return end
	-- giving things a real texture makes remix less confused
	FixupGUIMaterial(Material("vgui/white"), "materials/vgui/white.vmt")
	FixupGUIMaterial(Material("vgui/white_additive"), "materials/vgui/white_additive.vmt") 
	FixupGUIMaterial(Material("vgui/black"), "materials/vgui/black.vmt")
	FixupGUIMaterial(Material("white"), "white")
	FixupGUIMaterial(Material("VGUI_White"), "VGUI_White")
	FixupGUIMaterial(Material("!VGUI_White"), "VGUI_White") -- Dynamically created in vgui2.dll I think.
	FixupGUIMaterial(Material("!white"), "white")
end

CreateClientConVar(	"rtx_fixmaterials", 1,  true, false) 
CreateClientConVar(	"rtx_fixgui", 1,  true, false) 
local due = false -- a map that starts in Source has both done on the first return
local function RTXLoadMaterialFixer()
    due = NativeLoaderRasterActive == true
    concommand.Add( "rtx_fixmaterials_fixnow", MaterialFixups)
    concommand.Add( "rtx_fixgui_fixnow", GUIFixups)
    -- start fixing up materials, can freeze the game :(
    if (GetConVar( "rtx_fixmaterials" ):GetBool()) then MaterialFixups() end
    if (GetConVar( "rtx_fixgui" ):GetBool()) then GUIFixups() end
end

hook.Add( "InitPostEntity", "RTXReady_MaterialFixer", RTXLoadMaterialFixer)  

-- Source reloads these materials when it changes shader families. The solid
-- VGUI brushes then have no texture on the fixed path, leaving just the text.
-- Use the same switch as startup and leave the directory scans out of the transition: what they
-- changed is written again with all other values (the companion's _nativeloader_material_writes.lua).
hook.Add("NativeLoaderRendererChanged", "RTXReady_GuiMaterialRestore", function(traced)
    if not traced then return end
    if due then RTXLoadMaterialFixer() return end
    if GetConVar("rtx_fixgui"):GetBool() then GUIFixups() end
end)
