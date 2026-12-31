-- Copyright (c) 2026 Terry Reinert
-- SPDX-License-Identifier: BSL-1.0

-- Check that the binding sources only read standard globals and never
-- assign globals. A misspelled or undeclared variable in Lua silently reads
-- a nil global, so this catches it from the LuaJIT bytecode listing.
--
-- Usage: luajit TestGlobals.lua <source.lua>...

luaunit = require("luaunit")
local bytecode = require("jit.bc")

local sources = {}
for i = 1, #arg do sources[i] = arg[i] end

local allowedGlobals = {}
for name in string.gmatch([[
    _G _VERSION assert collectgarbage dofile error gcinfo getfenv getmetatable ipairs
    load loadfile loadstring module newproxy next pairs pcall print rawequal rawget
    rawset require select setfenv setmetatable tonumber tostring type unpack xpcall
    bit coroutine debug ffi io jit math os package string table
]], "%S+") do
    allowedGlobals[name] = true
end

-- List the bytecode in-process, as luajit -bl would, so no shell command
-- has to quote the interpreter or source paths.
local function bytecodeListing(source)
    local chunk, err = loadfile(source)
    if not chunk then error("could not load " .. source .. ": " .. err) end
    local parts = {}
    local writer = {
        write = function(_, text) table.insert(parts, text) end,
        flush = function() end,
    }
    bytecode.dump(chunk, writer, true)
    return table.concat(parts)
end

local function globalAccesses(source)
    local listing = bytecodeListing(source)
    if not listing:match("^%-%- BYTECODE %-%-") then
        error("unexpected bytecode listing for " .. source .. ": " .. listing)
    end
    local accesses = {}
    for line in listing:gmatch("[^\n]+") do
        local op, name = line:match("^%d+%s+(G[GS]ET).-; \"([^\"]+)\"")
        if op then table.insert(accesses, {op = op, name = name}) end
    end
    return accesses
end

function testNoUndeclaredGlobals()
    luaunit.assertTrue(#sources > 0, "no source files given")
    local problems = {}
    for _, source in ipairs(sources) do
        for _, access in ipairs(globalAccesses(source)) do
            if access.op == "GSET" or not allowedGlobals[access.name] then
                table.insert(problems, string.format("%s: %s %s", source, access.op, access.name))
            end
        end
    end
    luaunit.assertEquals(problems, {})
end

local runner = luaunit.LuaUnit.new()
os.exit(runner:runSuite("--pattern", "testNoUndeclaredGlobals"))
