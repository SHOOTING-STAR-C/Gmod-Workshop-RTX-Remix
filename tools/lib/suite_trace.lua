-- Writes the name of every file this LuaJIT process opens for reading to the file NL_TRACE_FILES names, one a line, so
-- that tools/check.py knows what a test's Lua read. LUA_INIT=@<this file> runs it before the script. The functions keep
-- their results, their errors and (they end in a tail call) their place on the stack; nothing global is added.
local name = os.getenv('NL_TRACE_FILES')
if not name or name == '' then return end
local open, lines, input, load_file, do_file = io.open, io.lines, io.input, loadfile, dofile
local search, loaders = package.searchpath, package.loaders
local seen, out = {}, nil

local function note(path)
	if type(path) ~= 'string' or seen[path] then return end
	seen[path] = true
	out = out or open(name, 'ab')
	if out then out:write(path, '\n') out:flush() end
end

io.open = function(path, mode, ...)
	if mode == nil or (type(mode) == 'string' and not mode:find('[wa]')) then note(path) end
	return open(path, mode, ...)
end
io.lines = function(...) note((...)) return lines(...) end
io.input = function(...) note((...)) return input(...) end
loadfile = function(...) note((...)) return load_file(...) end
dofile = function(...) note((...)) return do_file(...) end
if loaders and search then
	local find = loaders[2]
	loaders[2] = function(module)
		note((search(module, package.path)))
		return find(module)
	end
end
