-- test_html_menu: a test, and an example of a window that is a web page. F9 opens and closes it. The plugin BlurCef is necessary.
--
-- The page is test_html_menu\test_html_menu.html: a window with liquid, and the buttons float on it. Each button runs a function of this file:
-- BlurCef.call("slow") in the page runs the function slow() below, and gets its result.

local window
on_key("F9", function()
    if window then
        window:toggle()
    else -- the first time: this also starts the browser
        window = cef.open("test_html_menu/test_html_menu.html", { mouse = true })
    end
end)

-- Tells the page which buttons are on. The page calls this function when it shows.
function state()
    local has_doors, is_open = pcall(car.is_open, "Door Left") -- pcall: without the plugin BlurTriggers, this is an error
    return { slow = game_speed() < 1, moon = tune["Vehicle.Gravity"] > -9, doors = has_doors and is_open or false }
end

-- Each of these three functions sets something to on or off, and returns true when it is on.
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
