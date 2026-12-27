-- Native loader (ADR 0395): nothing of this add-on in a start where this machine's loader did not start RTX (an off switch such as -nonativeloader, a removed loader), as the companion's first autorun answers.
if NativeLoaderRTXStart and not NativeLoaderRTXStart() then return end
local submit = halo.Add
halo.Add = function(...)
    if NativeLoaderDX9Active and submit then return submit(...) end
end
