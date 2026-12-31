-- test_html_menu: a rough test, and an example of a window that is made of a web page. F9 opens and closes it. It needs the plugin BlurCef.
--
-- The page is test_html_menu\test_html_menu.html: a window full of liquid, and the buttons float on it. Each button runs a function of this file:
-- BlurCef.call("slow") in the page runs slow() down here, and gets what that returns.

local window
on_key("F9", function()
    if window then
        window:toggle()
    else -- the browser starts when somebody opens the window for the first time
        window = cef.open("test_html_menu/test_html_menu.html", { mouse = true })
    end
end)

-- What is switched on. The page asks for this when it appears.
function state()
    local has_doors, is_open = pcall(car.is_open, "Door Left") -- without the plugin BlurTriggers this is an error
    return { slow = game_speed() < 1, moon = tune["Vehicle.Gravity"] > -9, doors = has_doors and is_open or false }
end

-- These three switch something on or off, and return how it is now.
function slow()
    return game_speed(game_speed() < 1 and 1 or 0.35) < 1
end

function moon()
    local is_on = tune["Vehicle.Gravity"] > -9
    if is_on then
        tune.reset("Vehicle.Gravity")
    else
        tune["Vehicle.Gravity"] = -1.6
    end
    return not is_on
end

function doors()
    local is_open = not car.is_open("Door Left")
    for _, side in ipairs({ "Left", "Right" }) do
        if is_open then
            car.open("Door " .. side)
        else
            car.close("Door " .. side)
        end
    end
    return is_open
end

function nitro()
    if not in_race() then
        error("Nitro needs a race", 0)
    end
    tune["Perks.Gift.Any.VehicleIndex"] = Amax.GetPlayerVehicleIndex(0)
    tune["Perks.Gift.Any.Type"] = "Nitrous"
    tune.run("Perks.Gift.Any.GrantPerk")
end

function next_song()
    if not music.skip(1) then
        error("There is no song now", 0)
    end
end
