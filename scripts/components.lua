-- Used at solution generation and before native builds. Only include headers
-- explicitly opting into the component contract. Never execute component code.
local function discover(root)
    local inputs = os.matchfiles(path.join(root, "VanaheimEngine/Custom/*.component.h"))
    table.sort(inputs)
    local lines, names = {}, {}
    for _, file in ipairs(inputs) do
        local name = path.getname(file):match("^([A-Za-z][A-Za-z0-9_]*)%.component%.h$")
        assert(name, "Expected Identifier.component.h: " .. file)
        table.insert(lines, '#include "../VanaheimEngine/Custom/' .. name .. '.component.h"')
        table.insert(names, "Custom::" .. name .. "::schema")
    end
    table.insert(lines, "namespace Components {")
    table.insert(lines, "inline constexpr auto schemas = std::tie(spin, physicsBody, controller, interaction, health, zone"
        .. (#names > 0 and ", " .. table.concat(names, ", ") or "") .. ");")
    table.insert(lines, "}")
    local contents = table.concat(lines, "\n") .. "\n"
    local output = path.join(root, ".deps/ComponentList.inl")
    local previous = io.open(output, "rb")
    if previous then
        local old = previous:read("*a")
        previous:close()
        if old == contents then return end
    end
    local out = assert(io.open(output, "wb"))
    assert(out:write(contents))
    assert(out:close())
end

local repo = path.getabsolute(_SCRIPT_DIR .. "/..")
newaction {
    trigger = "components",
    description = "Refresh native component declarations",
    execute = function() discover(repo) end
}
return discover
