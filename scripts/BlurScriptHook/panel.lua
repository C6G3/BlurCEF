-- A window made of a web page: F9 opens and shuts it. It needs the plugin BlurCef.
--
-- The page is panel\panel.html. Its buttons run the functions of this file: BlurCef.call("toggle", "Bonnet") in the page runs
-- toggle("Bonnet") down here, and gets what that returns.

local PARTS = { "Door Left", "Door Right", "Bonnet", "Boot", "Window Left", "Window Right" }

local panel
on_key("F9", function()
    if panel then
        panel:toggle()
    else -- the browser starts when somebody wants the panel for the first time
        panel = cef.open("panel/panel.html", { mouse = true })
    end
end)

-- What the page wants to know when it appears.
function state()
    local open = {}
    for _, part in ipairs(PARTS) do
        local ok, is_open = pcall(car.is_open, part) -- without the plugin BlurTriggers this is an error
        open[part] = ok and is_open
    end
    return { open = open, speed = game_speed(), gravity = tune["Vehicle.Gravity"] }
end

function toggle(part)
    return car.toggle(part)
end

function set_speed(factor)
    return game_speed(factor)
end

function set_gravity(value)
    tune["Vehicle.Gravity"] = value
end

-- Everything as the game has it.
function reset()
    game_speed(1)
    tune.reset("Vehicle.Gravity")
    return state()
end

function give(power_up)
    if not in_race() then
        error("Power-ups need a race", 0)
    end
    tune["Perks.Gift.Any.VehicleIndex"] = Amax.GetPlayerVehicleIndex(0)
    tune["Perks.Gift.Any.Type"] = power_up
    tune.run("Perks.Gift.Any.GrantPerk")
end

function say(text)
    notify(text)
end
