-- Native loader (ADR 0395): this file stands in for Sandbox's own gmod_lamp, whose file it shadows; in a start without RTX it runs Sandbox's instead, and nothing here runs.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then include("sandbox/entities/entities/gmod_lamp.lua") return end
-- Localized by the native-loader companion when bundled; standalone use keeps the English.
local bundle_i18n = CLIENT and file.Exists("nativeloader/i18n.lua", "LUA")
    and include("nativeloader/i18n.lua") or nil
local NL = bundle_i18n and bundle_i18n.A or function(text) return text end
local NP = bundle_i18n and bundle_i18n.P or function(text) return text end
local function NN(text) return text end

AddCSLuaFile()
-- A guest who plays without RTX runs Sandbox's own file from this one's first line. Here that file never runs, so it
-- never sends itself (ADR 0561).
AddCSLuaFile("sandbox/entities/entities/gmod_lamp.lua")
DEFINE_BASECLASS( "base_gmodentity" )

ENT.PrintName = NP("Lamp")
ENT.Editable = true

AccessorFunc( ENT, "Texture", "FlashlightTexture" )

-- Set up our data table
function ENT:SetupDataTables()

	self:NetworkVar( "Bool", 0, "On", { KeyName = "on", Edit = { type = "Boolean", order = 1, title = "#entedit.enabled" } } )
	self:NetworkVar( "Bool", 1, "Toggle", { KeyName = "toggle", Edit = { type = "Boolean", order = 2, title = "#tool.lamp.toggle" } } )
	self:NetworkVar( "Float", 0, "LightFOV", { KeyName = "fov", Edit = { type = "Float", order = 3, min = 10, max = 170, title = "#tool.lamp.fov" } } )
	self:NetworkVar( "Float", 1, "Distance", { KeyName = "dist", Edit = { type = "Float", order = 4, min = 64, max = 2048, title = "#tool.lamp.distance" } } )
	self:NetworkVar( "Float", 2, "Brightness", { KeyName = "bright", Edit = { type = "Float", order = 5, min = 0, max = 8, title = "#tool.lamp.brightness" } } )

	if ( SERVER ) then
		self:NetworkVarNotify( "On", self.OnUpdateLight )
		self:NetworkVarNotify( "LightFOV", self.OnUpdateLight )
		self:NetworkVarNotify( "Brightness", self.OnUpdateLight )
		self:NetworkVarNotify( "Distance", self.OnUpdateLight )
	end

end

-- Custom drive mode
function ENT:GetEntityDriveMode()

	return "drive_noclip"

end

function ENT:Initialize()

	if ( SERVER ) then

		self:PhysicsInit( SOLID_VPHYSICS )
		self:DrawShadow( false )

		local phys = self:GetPhysicsObject()
		if ( IsValid( phys ) ) then phys:Wake() end

	end

	if ( CLIENT ) then

		self.PixVis = util.GetPixelVisibleHandle()

	end
	self.RenderOverride = nil

end

if ( SERVER ) then

	function ENT:Think()

		self.BaseClass.Think( self )

		if ( !IsValid( self.flashlight ) ) then return end

		if ( string.FromColor( self.flashlight:GetColor() ) != string.FromColor( self:GetColor() ) ) then
			--self.flashlight:SetColor( self:GetColor() )
			self:UpdateLight()
		end

	end

	function ENT:OnTakeDamage( dmginfo )

		self:TakePhysicsDamage( dmginfo )

	end

	function ENT:Use( activator, caller )
	end

	function ENT:Switch( bOn )
		self:SetOn( bOn )
	end

	-- In Source each player's own computer projects the light (at the end of this file) and has to know the texture.
	function ENT:SetFlashlightTexture( texture )
		self.Texture = texture
		self:SetNW2String( "RTXLampTexture", isstring( texture ) and texture or "" )
	end

	function ENT:OnSwitch( bOn )

		if ( bOn && IsValid( self.flashlight ) ) then return end

		if ( !bOn ) then

			--SafeRemoveEntity( self.flashlight )
			--self.flashlight = nil
			return

		end

		--self.flashlight = ents.Create( "env_projectedtexture" )
		--self.flashlight:SetParent( self )

		-- The local positions are the offsets from parent..
		--self.flashlight:SetLocalPos( vector_origin )
		--self.flashlight:SetLocalAngles( angle_zero )

		--self.flashlight:SetKeyValue( "enableshadows", 1 )
		--self.flashlight:SetKeyValue( "nearz", 12 )
		--self.flashlight:SetKeyValue( "lightfov", math.Clamp( self:GetLightFOV(), 10, 170 ) )

		local dist = self:GetDistance()
		if ( !game.SinglePlayer() ) then dist = math.Clamp( dist, 64, 2048 ) end
		--self.flashlight:SetKeyValue( "farz", dist )

		local c = self:GetColor()
		local b = self:GetBrightness()
		if ( !game.SinglePlayer() ) then b = math.Clamp( b, 0, 8 ) end
		--self.flashlight:SetKeyValue( "lightcolor", Format( "%i %i %i 255", c.r * b, c.g * b, c.b * b ) )

		--self.flashlight:Spawn()

		--self.flashlight:Input( "SpotlightTexture", NULL, NULL, self:GetFlashlightTexture() )

	end

	function ENT:Toggle()

		self:SetOn( !self:GetOn() )

	end

	function ENT:OnUpdateLight( name, old, new )

		if ( name == "On" ) then
			self:OnSwitch( new )
		end

		if ( !IsValid( self.flashlight ) ) then return end

		if ( name == "LightFOV" ) then
			self.flashlight:Input( "FOV", NULL, NULL, tostring( math.Clamp( new, 10, 170 ) ) )
		elseif ( name == "Distance" ) then
			if ( !game.SinglePlayer() ) then new = math.Clamp( new, 64, 2048 ) end
			self.flashlight:SetKeyValue( "farz", new )
		elseif ( name == "Brightness" ) then
			local c = self:GetColor()
			local b = new
			if ( !game.SinglePlayer() ) then b = math.Clamp( b, 0, 8 ) end
			self.flashlight:SetKeyValue( "lightcolor", Format( "%i %i %i 255", c.r * b, c.g * b, c.b * b ) )
		end

	end

	function ENT:UpdateLight()

		if ( !IsValid( self.flashlight ) ) then return end

		self.flashlight:Input( "SpotlightTexture", NULL, NULL, self:GetFlashlightTexture() )
		self.flashlight:Input( "FOV", NULL, NULL, tostring( math.Clamp( self:GetLightFOV(), 10, 170 ) ) )

		local dist = self:GetDistance()
		if ( !game.SinglePlayer() ) then dist = math.Clamp( dist, 64, 2048 ) end
		self.flashlight:SetKeyValue( "farz", dist )

		local c = self:GetColor()
		local b = self:GetBrightness()
		if ( !game.SinglePlayer() ) then b = math.Clamp( b, 0, 8 ) end
		self.flashlight:SetKeyValue( "lightcolor", Format( "%i %i %i 255", c.r * b, c.g * b, c.b * b ) )

	end

	-- The rest is for client only
	return
end

-- Show the name of the player that spawned it..
function ENT:GetOverlayText()
	return self:GetPlayerName()
end

function ENT:Draw( flags )

	if ( NativeLoaderRasterActive == true ) then self:DrawModel( flags ) return end

    render.SuppressEngineLighting( true )
	if (self:GetOn()) then 
		--local newlight = {}
		--newlight.type = MATERIAL_LIGHT_SPOT
		--newlight.color = self:GetColor()
		--newlight.pos = LightPos
		--newlight.innerAngle = self:GetLightFOV()
		--newlight.outerAngle = self:GetLightFOV()
		--newlight.range = self:GetDistance()
		--newlight.angularFalloff = v._exponent
		--newlight.quadraticFalloff = v._quadratic_attn
		--newlight.linearFalloff = v._linear_attn
		--newlight.constantFalloff = v._constant_attn
		--newlight.dir = self:GetAngles()
		--render.SetLocalModelLights({newlight})
		local c = self:GetColor()
		render.SetLocalModelLights({{
			type = MATERIAL_LIGHT_SPOT,
			dir = self:GetAngles():Forward(),
			innerAngle = self:GetLightFOV()- 25,
			outerAngle = self:GetLightFOV(),
			color = Vector(c.r,c.g,c.b) * self:GetBrightness(),
			pos = self:GetPos() + (self:GetAngles():Forward()*16),
			range = self:GetDistance(),
		}})
	end
	-- Draw the model
	self:DrawModel()
    render.SuppressEngineLighting( false )

end

-- Source lights the map itself, so there a lamp is Sandbox's own again. Its functions are read from Sandbox's file when
-- Source is first drawn.
local stock
local function Stock()
	if ( stock ) then return stock end
	local own = ENT
	ENT = {}
	include( "sandbox/entities/entities/gmod_lamp.lua" )
	stock, ENT = ENT, own
	return stock
end
function ENT:GetLightInfo()
	local get = Stock().GetLightInfo
	return get and get( self ) or {}
end

local matLight = Material( "sprites/light_ignorez" )
--local matBeam = Material( "effects/lamp_beam" )
function ENT:DrawEffects()

	if ( NativeLoaderRasterActive == true and Stock().DrawEffects ) then return stock.DrawEffects( self ) end

-- 	-- No glow if we're not switched on!
-- 	if ( !self:GetOn() ) then return end

-- 	local LightNrm = self:GetAngles():Forward()
-- 	local ViewNormal = self:GetPos() - EyePos()
-- 	local Distance = ViewNormal:Length()
-- 	ViewNormal:Normalize()
-- 	local ViewDot = ViewNormal:Dot( LightNrm * -1 )
-- 	local LightPos = self:GetPos() + LightNrm * 5

-- 	-- glow sprite
-- 	--[[
-- 	render.SetMaterial( matBeam )

-- 	local BeamDot = BeamDot = 0.25

-- 	render.StartBeam( 3 )
-- 		render.AddBeam( LightPos + LightNrm * 1, 128, 0.0, Color( r, g, b, 255 * BeamDot) )
-- 		render.AddBeam( LightPos - LightNrm * 100, 128, 0.5, Color( r, g, b, 64 * BeamDot) )
-- 		render.AddBeam( LightPos - LightNrm * 200, 128, 1, Color( r, g, b, 0) )
-- 	render.EndBeam()
-- 	--]]

-- 	if ( ViewDot >= 0 ) then

-- 		render.SetMaterial( matLight )
-- 		local Visibile = util.PixelVisible( LightPos, 16, self.PixVis )

-- 		if ( !Visibile ) then return end

-- 		local Size = math.Clamp( Distance * Visibile * ViewDot * 2, 64, 512 )

-- 		Distance = math.Clamp( Distance, 32, 800 )
-- 		local Alpha = math.Clamp( ( 1000 - Distance ) * Visibile * ViewDot, 0, 100 )
-- 		local Col = self:GetColor()
-- 		Col.a = Alpha

-- 		render.DrawSprite( LightPos, Size, Size, Col )
-- 		render.DrawSprite( LightPos, Size * 0.4, Size * 0.4, Color( 255, 255, 255, Alpha ) )

-- 	end

end

ENT.WantsTranslucency = true -- If model is opaque, still call DrawTranslucent
function ENT:DrawTranslucent( flags )
	BaseClass.DrawTranslucent( self, flags )
	self:DrawEffects()
end

-- The light: Sandbox's server makes an env_projectedtexture for a lamp that is on, this one makes none (OnSwitch), for
-- path tracing has no use for it. While Source draws, this computer projects the same light itself. It runs only then.
local beams = {}
local toOldOrigin = Vector( 5, 0, 0 ) -- as Sandbox's OnSwitch
local function RemoveBeam( lamp )
	if ( IsValid( beams[ lamp ].light ) ) then beams[ lamp ].light:Remove() end
	beams[ lamp ] = nil
end
local function HasServersLight( lamp )
	for _, child in ipairs( lamp:GetChildren() ) do
		if ( child:GetClass() == "env_projectedtexture" ) then return true end
	end
	return false
end
local function Project()
	for lamp in pairs( beams ) do
		if ( !IsValid( lamp ) ) then RemoveBeam( lamp ) end
	end
	for _, lamp in ipairs( ents.FindByClass( "gmod_lamp" ) ) do
		local beam = beams[ lamp ]
		if ( !lamp.GetOn or !lamp:GetOn() or lamp:IsDormant() ) then
			if ( beam ) then RemoveBeam( lamp ) end
		elseif ( beam or !HasServersLight( lamp ) ) then
			if ( !beam ) then
				-- The game's own function: the wrapped one would make a Remix light of it as well.
				local make = RTXProjectedTextureWrapper and RTXProjectedTextureWrapper.Original or ProjectedTexture
				beam = { light = make() }
				beam.light:SetEnableShadows( true )
				beams[ lamp ] = beam
			end
			local light, info = beam.light, lamp:GetLightInfo()
			local distance, brightness = lamp:GetDistance(), lamp:GetBrightness()
			if ( !game.SinglePlayer() ) then
				distance, brightness = math.Clamp( distance, 64, 2048 ), math.Clamp( brightness, 0, 8 )
			end
			local texture = lamp:GetNW2String( "RTXLampTexture" )
			if ( texture == "" ) then texture = "effects/flashlight001" end
			if ( beam.texture != texture ) then
				beam.texture = texture
				light:SetTexture( texture )
			end
			light:SetPos( lamp:LocalToWorld( ( info.Offset or toOldOrigin ) - toOldOrigin ) )
			light:SetAngles( lamp:LocalToWorldAngles( info.Angle or angle_zero ) )
			light:SetNearZ( info.NearZ or 12 )
			light:SetFarZ( distance )
			light:SetFOV( math.Clamp( lamp:GetLightFOV(), 10, 170 ) )
			light:SetColor( lamp:GetColor() )
			light:SetBrightness( brightness )
			light:Update()
		end
	end
end
local function OnRenderer( traced )
	if ( !traced ) then hook.Add( "Think", "RTXLampsInSource", Project ) return end
	hook.Remove( "Think", "RTXLampsInSource" )
	for lamp in pairs( beams ) do RemoveBeam( lamp ) end
end
hook.Add( "NativeLoaderRendererChanged", "RTXLampsInSource", OnRenderer )
if ( NativeLoaderRasterActive == true ) then OnRenderer( false ) end
