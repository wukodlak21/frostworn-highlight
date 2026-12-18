-- Frostworn Highlight: settings window. The DLL (version.dll) reads the FWHL_* globals below.
-- both effects are optional: OFF until the player turns them on
local DEF = { oon = false, orgb = { 1, 0.84, 0.08 }, oth = 2,
              ron = false, rrgb = { 1, 0.84, 0.08 }, rsize = 0.50, rth = 0.032, rtype = 1, msize = 1.0 }
local db

local function push()
    FWHL_OON = db.oon and 1 or 0
    FWHL_OR, FWHL_OG, FWHL_OB = db.orgb[1], db.orgb[2], db.orgb[3]
    FWHL_OTH = db.oth
    FWHL_RON = db.ron and 1 or 0
    FWHL_RR, FWHL_RG, FWHL_RB = db.rrgb[1], db.rrgb[2], db.rrgb[3]
    FWHL_RSIZE, FWHL_RTH, FWHL_RTYPE = db.rsize, db.rth, db.rtype
    FWHL_MMULT = db.msize
end

local function sendRing() SendChatMessage(db.ron and "!hl ring" or "!hl off", "SAY") end

local f = CreateFrame("Frame", "FrostwornHighlightFrame", UIParent)
f:SetWidth(430); f:SetHeight(360); f:SetPoint("CENTER", 220, 0)
f:SetBackdrop({ bgFile = "Interface\\DialogFrame\\UI-DialogBox-Background", edgeFile = "Interface\\DialogFrame\\UI-DialogBox-Border",
    tile = true, tileSize = 32, edgeSize = 32, insets = { left = 11, right = 12, top = 12, bottom = 11 } })
f:SetMovable(true); f:EnableMouse(true); f:RegisterForDrag("LeftButton")
f:SetScript("OnDragStart", f.StartMoving); f:SetScript("OnDragStop", f.StopMovingOrSizing)
f:Hide(); tinsert(UISpecialFrames, "FrostwornHighlightFrame")

local function text(parent, str, x, y, font)
    local t = parent:CreateFontString(nil, "OVERLAY", font or "GameFontNormal")
    t:SetPoint("TOPLEFT", x, y); t:SetText(str); return t
end
text(f, "Frostworn Highlight", 140, -18, "GameFontNormalLarge")
local close = CreateFrame("Button", nil, f, "UIPanelCloseButton"); close:SetPoint("TOPRIGHT", -6, -6)
local backdrop = f:GetBackdrop()

local refresh = {}

local function check(name, label, x, y, key, after)
    local c = CreateFrame("CheckButton", name, f, "UICheckButtonTemplate")
    c:SetPoint("TOPLEFT", x, y); _G[name .. "Text"]:SetText(label)
    c:SetScript("OnClick", function(self) db[key] = self:GetChecked() and true or false; push(); if after then after() end end)
    refresh[#refresh + 1] = function() c:SetChecked(db[key]) end
end

local function swatch(x, y, key)
    local b = CreateFrame("Button", nil, f, "UIPanelButtonTemplate")
    b:SetPoint("TOPLEFT", x, y); b:SetWidth(120); b:SetHeight(22); b:SetText("Color...")
    local s = f:CreateTexture(nil, "OVERLAY"); s:SetPoint("LEFT", b, "RIGHT", 8, 0); s:SetWidth(22); s:SetHeight(22)
    local function paint() s:SetTexture(db[key][1], db[key][2], db[key][3], 1) end
    b:SetScript("OnClick", function()
        local old = { db[key][1], db[key][2], db[key][3] }
        ColorPickerFrame:Hide()
        ColorPickerFrame.hasOpacity = false
        ColorPickerFrame.func = function()
            local r, g, bl = ColorPickerFrame:GetColorRGB(); db[key] = { r, g, bl }; paint(); push()
        end
        ColorPickerFrame.cancelFunc = function() db[key] = old; paint(); push() end
        ColorPickerFrame:SetColorRGB(old[1], old[2], old[3])
        ColorPickerFrame:SetFrameStrata("FULLSCREEN_DIALOG")
        ColorPickerFrame:Show()
    end)
    refresh[#refresh + 1] = paint
end

local function slider(name, label, x, y, key, lo, hi, step)
    local s = CreateFrame("Slider", name, f, "OptionsSliderTemplate")
    s:SetPoint("TOPLEFT", x, y); s:SetWidth(170); s:SetMinMaxValues(lo, hi); s:SetValueStep(step)
    _G[name .. "Text"]:SetText(label); _G[name .. "Low"]:SetText("-"); _G[name .. "High"]:SetText("+")
    s:SetScript("OnValueChanged", function(self, v) if db then db[key] = v; push() end end)
    refresh[#refresh + 1] = function() s:SetValue(db[key]) end
end

-- ring
text(f, "Ring under feet", 30, -48)
check("FWHLRingOn", "Enabled", 26, -64, "ron", sendRing)
swatch(30, -100, "rrgb")
slider("FWHLRingSize", "Size", 34, -148, "rsize", 0.35, 0.82, 0.01)
slider("FWHLRingThick", "Thickness", 34, -192, "rth", 0.012, 0.075, 0.001)
text(f, "Style", 30, -225)
local styles = { "Arrow ring", "Plain ring", "Double ring", "Double arrow" }
local radios = {}
for i, n in ipairs(styles) do
    local r = CreateFrame("CheckButton", "FWHLStyle" .. i, f, "UIRadioButtonTemplate")
    r:SetPoint("TOPLEFT", 30, -225 - i * 22); _G["FWHLStyle" .. i .. "Text"]:SetText(n)
    r:SetScript("OnClick", function() db.rtype = i; for k, o in ipairs(radios) do o:SetChecked(k == i) end; push() end)
    radios[i] = r
end
refresh[#refresh + 1] = function() for k, o in ipairs(radios) do o:SetChecked(k == db.rtype) end end

-- outline
text(f, "Character outline", 240, -48)
check("FWHLOutOn", "Enabled", 236, -64, "oon")
swatch(240, -100, "orgb")
slider("FWHLOutThick", "Thickness", 244, -148, "oth", 1, 4.5, 0.1)
text(f, "Ring on mounts", 240, -225)
slider("FWHLMountSize", "Size", 244, -262, "msize", 0.5, 2.0, 0.05)

local reset = CreateFrame("Button", nil, f, "UIPanelButtonTemplate")
reset:SetPoint("BOTTOMRIGHT", -24, 22); reset:SetWidth(100); reset:SetHeight(22); reset:SetText("Defaults")

local function copy(t) local c = {} for k, v in pairs(t) do c[k] = type(v) == "table" and { v[1], v[2], v[3] } or v end return c end
local function show() for _, fn in ipairs(refresh) do fn() end end
reset:SetScript("OnClick", function() for k, v in pairs(copy(DEF)) do db[k] = v end; push(); show() end)

SLASH_FWHL1 = "/hl"
SLASH_FWHL2 = "/highlight"
-- standalone window (/hl)
local function standalone()
    f:SetParent(UIParent); f:ClearAllPoints(); f:SetPoint("CENTER", 220, 0)
    f:SetBackdrop(backdrop); f:SetMovable(true); f:EnableMouse(true); close:Show()
end
SlashCmdList.FWHL = function()
    if f:IsShown() and f:GetParent() == UIParent then f:Hide() else standalone(); show(); f:Show() end
end

-- the same controls as a page in the Video options (next to Resolution / Effects)
if OptionsFrame_AddCategory and VideoOptionsFrame then
    local panel = CreateFrame("Frame", "FrostwornHighlightVideoPanel", VideoOptionsFramePanelContainer)
    panel.name = "Highlight"
    panel:Hide()
    panel:SetScript("OnShow", function(self)
        f:SetParent(self); f:ClearAllPoints(); f:SetPoint("TOPLEFT", self, "TOPLEFT", 0, 0)
        f:SetFrameLevel(self:GetFrameLevel() + 2)
        f:SetBackdrop(nil); f:SetMovable(false); f:EnableMouse(false); close:Hide()
        show(); f:Show()
    end)
    panel:SetScript("OnHide", function(self) if f:GetParent() == self then f:Hide() end end)
    OptionsFrame_AddCategory(VideoOptionsFrame, panel)
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("ADDON_LOADED"); ev:RegisterEvent("PLAYER_LOGIN")
local wait
ev:SetScript("OnEvent", function(_, e, name)
    if e == "ADDON_LOADED" and name == "FrostwornHighlight" then
        FrostwornHighlightDB = FrostwornHighlightDB or {}
        db = FrostwornHighlightDB
        for k, v in pairs(copy(DEF)) do if db[k] == nil then db[k] = v end end
        push()
    elseif e == "PLAYER_LOGIN" then
        wait = 5
        ev:SetScript("OnUpdate", function(self, dt)
            wait = wait - dt
            if wait > 0 then return end
            self:SetScript("OnUpdate", nil)
            if db.ron then sendRing() end
        end)
        DEFAULT_CHAT_FRAME:AddMessage("|cff66CCFF[Frostworn Highlight]|r type /hl to open settings.")
    end
end)
