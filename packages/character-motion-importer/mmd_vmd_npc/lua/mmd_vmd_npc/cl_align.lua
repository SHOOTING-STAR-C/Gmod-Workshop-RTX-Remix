-- Match one player's replacement to the dance's own track. Only the timing
-- result is saved. The two analysis channels are private, silent and temporary.
local Music = MMDVMDNPC.Music
local Align = {}
Music.Align = Align
local enabled = CreateClientConVar("mmd_vmd_npc_auto_sync", "1", true, false, MMDVMDNPC.L("mmd_vmd_npc.own_music.auto_sync"))
local min, max, abs, floor = math.min, math.max, math.abs, math.floor
local BANDS, HOP, LIMIT = 6, 0.04, 76
local running, queue, jobs, status = nil, {}, {}, {}
local HOOK = "MMDVMDNPCMusicMatch"

-- Six log-energy bands. Compare changes rather than volume so that mastering,
-- channel count and fades have little influence on the result.
local function spectrum(source)
    local channel, bins = source.channel, source.bins
    local count = channel:FFT(bins, FFT_1024)
    if not count or count < 128 then return end
    local power, left = {}, 2
    for band = 1, BANDS do
        local right = min(source.ends[band], count)
        local energy = 0
        for i = left, right do energy = energy + bins[i] * bins[i] end
        power[band] = math.log(1e-8 + energy)
        left = right + 1
    end
    return power
end

-- Each channel has its own clock, even if Play was called on the same frame.
-- Resample both onto a common time grid. Do not correlate missing frames.
function Align.Sample(s, at, power)
    local before, last = s.before, s.last
    if not power or at ~= at or at < 0 or at > LIMIT + 1 or last and at <= last then return end
    local rows = s.rows
    while (#rows + 1) * HOP <= at do
        local i = #rows + 1
        local row = false
        if before and at - last <= 0.18 then
            local t = ((i * HOP) - last) / (at - last)
            row = {}
            for b = 1, BANDS do row[b] = before[b] + (power[b] - before[b]) * t end
        end
        rows[i] = row
        local old = rows[i - 2]
        if row and old then
            local change, energy = {}, 0
            for b = 1, BANDS do
                local delta = math.Clamp(row[b] - old[b], -3, 3)
                change[b] = delta
                energy = energy + delta * delta
            end
            change[0] = energy
            s.features[i] = change
        end
    end
    s.before, s.last = power, at
end

-- Compare two halves independently. Periodic beats, silence, unrelated audio
-- and a single coincident transient must not replace the manual offset.
function Align.Match(a, b, checkpoint)
    local n, m = #a.rows, #b.rows
    local need = max(90, min(220, floor(min(n, m) * 0.55)))
    local radius = floor(Music.OwnOffsetLimit / HOP)
    local best, peak, scores = nil, 0, {}
    for lag = max(need - n, -radius), min(m - need, radius) do
        local first, last = max(1, 1 - lag), min(n, m - lag)
        local middle = floor((first + last) / 2)
        local score = 0
        for half = 1, 2 do
            local xx, yy, xy, active = 0, 0, 0, 0
            for i = half == 1 and first or middle + 1, half == 1 and middle or last do
                local x, y = a.features[i], b.features[i + lag]
                if x and y then
                    xx, yy = xx + x[0], yy + y[0]
                    if x[0] > 0.1 and y[0] > 0.1 then active = active + 1 end
                    for band = 1, BANDS do xy = xy + x[band] * y[band] end
                end
            end
            local match = active >= 15 and xy / math.sqrt(max(xx * yy, 1e-12)) or 0
            if match < 0.32 then score = 0 break end
            score = score + match * 0.5
        end
        scores[lag] = score
        if score > peak then best, peak = lag, score end
        if checkpoint then checkpoint() end
    end
    if not best or peak < 0.56 then return nil end
    for lag, score in pairs(scores) do
        if abs(lag - best) > 3 and score > peak - 0.11 then return nil end
    end
    -- Interpolate the peak to below a frame of a 30 fps motion.
    local l, r = scores[best - 1] or 0, scores[best + 1] or 0
    local fine = math.Clamp((r - l) / max(1e-9, 2 * (2 * peak - l - r)), -0.5, 0.5)
    return (best + fine) * HOP, peak
end

local function stop(source)
    if source and IsValid(source.channel) then source.channel:Stop() end
end

local function finish(job, result, offset)
    if jobs[job.id] ~= job then return end
    jobs[job.id] = nil
    if running == job then running = nil end
    stop(job.a)
    stop(job.b)
    status[job.id] = result
    if offset and Music.SetOwnOffset(job.id, offset, job.entry) then return end
    if result then hook.Run("MMDVMDNPCOwnMusicChanged", job.id) end
end

function Align.Cancel(id)
    if jobs[id] then finish(jobs[id]) end
    status[id] = nil
end

function Align.Status(id) return status[id] end

local function load(job, key, path)
    Music.OpenForAnalysis(path, function(channel)
        if not IsValid(channel) then finish(job, "uncertain") return end
        if running ~= job then channel:Stop() return end
        local s = { channel = channel, rows = {}, features = {}, bins = {}, ends = {} }
        job[key] = s
        if not channel.FFT or not channel.GetLength or not channel.GetTime or not channel.SetVolume then
            finish(job, "uncertain")
            return
        end
        channel:SetVolume(0)
        local rate = channel.GetSamplingRate and channel:GetSamplingRate() or 44100
        for i, hz in ipairs({ 140, 350, 800, 1750, 3800, 8500 }) do
            s.ends[i] = floor(hz * 1024 / max(8000, rate)) + 1
        end
        if not job.a or not job.b then return end
        local length = min(job.a.channel:GetLength(), job.b.channel:GetLength())
        if length < 4 then finish(job, "uncertain") return end
        job.length = min(LIMIT, length - 0.2)
        job.goal = min(12, job.length)
        job.deadline = RealTime() + job.length + 15
        for _, source in ipairs({ job.a, job.b }) do
            if source.channel.SetPlaybackRate then source.channel:SetPlaybackRate(1.5) end
            source.channel:Play()
        end
    end)
end

local function begin(job, path, offset)
    if running ~= job or job.loading then return end
    if not path or path == "" then finish(job, "no_reference") return end
    job.loading, job.base, job.deadline = true, tonumber(offset) or 0, RealTime() + 12
    load(job, "a", path)
    if running == job then load(job, "b", job.entry.sound) end
end

local function process(job)
    if not enabled:GetBool() then
        finish(job)
        hook.Run("MMDVMDNPCOwnMusicChanged", job.id)
        return
    end
    if RealTime() > job.deadline then finish(job, "uncertain") return end
    if not job.loading then
        if job.requested then return end
        job.requested = true
        local meta = (MMDVMDNPC.MotionDetails or {})[job.id]
        local offset = (MMDVMDNPC.AudioOffsets or {})[job.id]
        if meta and meta.musicSound and offset ~= nil then begin(job, meta.musicSound, offset)
        else MMDVMDNPC.RequestAudioSettings(job.id) end
        return
    end
    if not job.length then return end
    if not job.search then
        local both = true
        for _, s in ipairs({ job.a, job.b }) do
            if not IsValid(s.channel) then finish(job, "uncertain") return end
            local t = s.channel:GetTime()
            if not s.last or t - s.last >= HOP * 0.4 then Align.Sample(s, t, spectrum(s)) end
            if not s.last or s.last < job.goal then both = false end
        end
        if not both then return end
        job.search = coroutine.create(function()
            return Align.Match(job.a, job.b, function()
                if SysTime() >= job.budget then coroutine.yield() end
            end)
        end)
    end
    job.budget = SysTime() + 0.001
    local ok, lag = coroutine.resume(job.search)
    if not ok then finish(job, "uncertain") return end
    if coroutine.status(job.search) ~= "dead" then return end
    job.search = nil
    if lag then
        -- Own time = reference time + lag. Positive saved offsets delay playback.
        local offset = job.base - lag
        if abs(offset) <= Music.OwnOffsetLimit then finish(job, "matched", math.Round(offset, 3)) return end
    end
    if job.goal == job.length then finish(job, "uncertain") return end
    job.goal = min(job.goal * 2.5, job.length)
end

local function think()
    while not running and #queue > 0 do
        local job = table.remove(queue, 1)
        if jobs[job.id] == job then running, job.deadline = job, RealTime() + 6 end
    end
    if not running then hook.Remove("Think", HOOK) return end
    local job = running
    if not pcall(process, job) then finish(job, "uncertain") end
end

hook.Add("MMDVMDNPCAudioSettingsUpdated", HOOK, function(id, offset, path)
    if running and running.id == id and running.requested then begin(running, path, offset) end
end)
hook.Add("ShutDown", HOOK, function()
    if running then finish(running) end
    queue, jobs = {}, {}
end)

function Align.Start(id, entry)
    Align.Cancel(id)
    if not enabled:GetBool() or not entry then return end
    local job = { id = id, entry = entry }
    jobs[id], status[id] = job, "matching"
    queue[#queue + 1] = job
    hook.Add("Think", HOOK, think)
end
