--------------------------------------------------------------------------------
-- GlobalScalingUI (WoW 3.3.5a Companion Addon for mod-global-scaling v2.3.0)
-- Zero MPQ / Zero SQL - Real-time sync via CHAT_MSG_ADDON (prefix "GSC")
--------------------------------------------------------------------------------

local ADDON_NAME   = "GlobalScalingUI"
local ADDON_PREFIX = "GSC"

local ENV_LABELS = {
    [0] = "Overworld",
    [1] = "Dungeon",
    [2] = "Raid",
    [3] = "Battleground / Arena",
}

local RANK_OW_LABELS = {
    [0] = "Normal (0)",
    [1] = "Elite (1)",
    [2] = "Rare Elite (2)",
    [3] = "Boss / Skull (3)",
    [4] = "Rare (4)",
    [5] = "Trigger (5)",
}

local RANK_INST_LABELS = {
    [0] = "Trash (0)",
    [1] = "Commander (1)",
    [2] = "Mini-Boss (2)",
    [3] = "Skull Boss (3)",
    [4] = "Trash / Rare (4)",
    [5] = "Trigger (5)",
}

local CONTINENT_CHOICES = {
    { id = "all", label = "All 4 Continents" },
    { id = "0",   label = "Eastern Kingdoms (0)" },
    { id = "1",   label = "Kalimdor (1)" },
    { id = "530", label = "Outland (530)" },
    { id = "571", label = "Northrend (571)" },
}

local DEFAULT_DB = {
    showMinimap     = true,
    minimapAngle    = 195,
    showHUD         = false,
    lockHUD         = false,
    autoTargetSync  = true,
    showUnitTooltip = true,
    showEnvBanner   = true,
    showQuestToasts = true,
    playSounds      = true,
    hudPoint        = { "TOPRIGHT", "UIParent", "TOPRIGHT", -220, -285 },
    panelPoint      = { "CENTER",   "UIParent", "CENTER",   0,    0    },
}

local GS = {
    synced  = false,
    isAdmin = false,
    state = {
        enable      = true,
        affDun      = true,
        affRaid     = true,
        affBG       = false,
        owLvl       = 80,
        dunLvl      = 80,
        raidLvl     = 80,
        multGen     = 1.0,
        multOW      = 1.0,
        multHP      = 1.0,
        multDmg     = 1.0,
        multSpell   = 1.0,
        elemMelee   = 0.38,
        elemWeapon  = 0.38,
        qXpOn       = false,
        qXpMult     = 1.0,
        qXpMaxGold  = true,
        qXpGoldMult = 1.0,
        qXpVis      = true,
        goldOn      = true,
        goldMaxR    = 20.0,
        visRank     = true,
    },
    expansions = {
        [0] = { hp = 1.0, dmg = 1.0, spell = 1.0, spExp = 1.20 },
        [1] = { hp = 1.0, dmg = 1.0, spell = 1.0, spExp = 1.00 },
        [2] = { hp = 1.0, dmg = 1.0, spell = 1.0, spExp = 1.00 },
    },
    owRanks = {
        [0] = { hp = 1.0,  dmg = 1.0,  spell = 1.0 },
        [1] = { hp = 5.0,  dmg = 14.5, spell = 7.0 },
        [2] = { hp = 9.0,  dmg = 16.5, spell = 8.0 },
        [3] = { hp = 15.0, dmg = 18.5, spell = 9.0 },
    },
    instRanks = {
        hasInst = false,
        [0] = { hp = 1.0, dmg = 1.0, spell = 1.0 },
        [1] = { hp = 1.0, dmg = 1.0, spell = 1.0 },
        [2] = { hp = 1.0, dmg = 1.0, spell = 1.0 },
        [3] = { hp = 1.0, dmg = 1.0, spell = 1.0 },
    },
    sizes = {
        owContId    = 0,
        owTrash     = 1.0,
        owElite     = 1.5,
        owRareElite = 1.5,
        owRare      = 1.5,
        owBoss      = 1.5,
        mapTrash    = 1.0,
        mapBoss     = 1.0,
    },
    follow = {
        fpOn         = false,
        fpOW         = true,
        fpDun        = true,
        fpRaid       = false,
        fpOnlyAround = false,
        fpRadius     = 200,
        fpFallback   = true,
        fpManual     = false,
        fpLvl        = 0,
        fpName       = "",
        ilOn         = false,
        ilDun        = true,
        ilRaid       = true,
        ilPrio       = true,
    },
    promote = {
        dynOn     = false,
        trash     = false,
        elite     = false,
        city      = false,
        dun       = false,
        raid      = false,
        bg        = false,
        defRadius = 150,
        zoneCount = 0,
        zones     = {},
    },
    env = {
        mapId          = 0,
        diff           = 0,
        envType        = 0,
        isExcluded     = false,
        isActiveHere   = true,
        effBaseLvl     = 80,
        lvlSource      = "Fixed",
        instLeaderName = "",
        instLeaderLvl  = 0,
        sizeOW         = true,
        sizeMap        = true,
        sizeFriendly   = false,
    },
    target = {
        valid        = false,
        guidRaw      = "",
        entry        = 0,
        diffEntry    = 0,
        envType      = 0,
        isCustom     = false,
        isElemMelee  = false,
        isExcluded   = false,
        nativeRank   = 0,
        effRank      = 0,
        nativeLvl    = 0,
        liveLvl      = 0,
        lvlBonus     = 0,
        rankSource   = "Native",
        name         = "",
        hpMult       = 1.0,
        dmgMult      = 1.0,
        spellMult    = 1.0,
        dotMult      = 1.0,
        armorMult    = 1.0,
        intHp        = 1.0,
        intDmg       = 1.0,
        intSpell     = 1.0,
        intDoT       = 1.0,
        intHeal      = 1.0,
        intCoreSp    = 1.0,
        effGoldMult  = 1.0,
        cfgGoldMult  = 1.0,
        scale        = 1.0,
        maxHp        = 0,
        armor        = 0,
        ap           = 0,
        isForceBoss  = false,
        hasSizeOv    = false,
        customSize   = 1.0,
        customBaseLv = 0,
    },
    lastBannerMapId = -1,
    lastTargetGuid  = "",
    demoMode        = false,
    contChoiceIdx   = 1,
    tuneRankMode    = 0, -- 0 = Overworld Ranks, 1 = Current Instance Ranks
}

local UI = {}

--------------------------------------------------------------------------------
-- Utility helpers (WoW 3.3.5a Lua 5.1 safe)
--------------------------------------------------------------------------------

local function PrintMsg(msg)
    DEFAULT_CHAT_FRAME:AddMessage("|cff33ff99[Global Scaling]|r " .. tostring(msg))
end

local function SafePlaySound(soundName)
    if GlobalScalingUIDB and GlobalScalingUIDB.playSounds and soundName then
        pcall(PlaySound, soundName)
    end
end

local function SendServerCmd(cmd)
    if not cmd or cmd == "" then return end
    SendChatMessage(cmd, "SAY")
end

local function ParseInputNumber(editBox, minVal, maxVal, isInt)
    local raw = (editBox and editBox:GetText()) or ""
    raw = string.gsub(raw, ",", ".")
    raw = string.gsub(raw, "^%s*(.-)%s*$", "%1")
    local num = tonumber(raw)
    if not num then return nil end
    if isInt then num = math.floor(num + 0.5) end
    if minVal and num < minVal then num = minVal end
    if maxVal and num > maxVal then num = maxVal end
    return num
end

local function SyncEditBoxText(eb, text)
    if eb and not eb:HasFocus() then
        eb:SetText(tostring(text))
    end
end

local function CreateNumericBox(parent, name, width, maxLetters, onSubmit)
    local eb = CreateFrame("EditBox", name, parent, "InputBoxTemplate")
    eb:SetSize(width, 20)
    eb:SetAutoFocus(false)
    eb:SetMaxLetters(maxLetters or 6)
    eb:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)
    eb:SetScript("OnEnterPressed", function(self)
        self:ClearFocus()
        if onSubmit then onSubmit(self) end
    end)
    return eb
end

local function FormatCopper(copper)
    copper = math.max(0, math.floor(tonumber(copper) or 0))
    local g = math.floor(copper / 10000)
    local s = math.floor((copper % 10000) / 100)
    local c = copper % 100
    if g > 0 then
        return string.format("|cffffd700%dg|r |cffd8e2eb%ds|r |cffcd7f32%dc|r", g, s, c)
    elseif s > 0 then
        return string.format("|cffd8e2eb%ds|r |cffcd7f32%dc|r", s, c)
    end
    return string.format("|cffcd7f32%dc|r", c)
end

local function FormatNumber(n)
    n = math.floor(tonumber(n) or 0)
    if n >= 1000000 then return string.format("%.2fM", n / 1000000)
    elseif n >= 10000 then return string.format("%.1fk", n / 1000)
    end
    return tostring(n)
end

local function GetDiffLabel(envType, diff)
    if envType == 1 then return (diff == 1) and "Heroic" or "Normal"
    elseif envType == 2 then
        if diff == 0 then return "10 Normal"
        elseif diff == 1 then return "25 Normal"
        elseif diff == 2 then return "10 Heroic"
        elseif diff == 3 then return "25 Heroic"
        end
    end
    return ""
end

local function GetRankLabel(rankId, envType)
    if envType == 1 or envType == 2 then
        return RANK_INST_LABELS[rankId] or ("Rank " .. tostring(rankId))
    end
    return RANK_OW_LABELS[rankId] or ("Rank " .. tostring(rankId))
end

local function ApplyBackdrop(frame, bgAlpha, borderR, borderG, borderB)
    frame:SetBackdrop({
        bgFile   = "Interface\\DialogFrame\\UI-DialogBox-Background",
        edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border",
        tile     = true,
        tileSize = 16,
        edgeSize = 14,
        insets   = { left = 3, right = 3, top = 3, bottom = 3 },
    })
    frame:SetBackdropColor(0.06, 0.08, 0.11, bgAlpha or 0.92)
    frame:SetBackdropBorderColor(borderR or 0.25, borderG or 0.80, borderB or 0.55, 0.90)
end

local function FormatToggleBtn(btn, label, isOn)
    if not btn then return end
    if isOn then
        btn:SetText(label .. ": |cff40ff80ON|r")
    else
        btn:SetText(label .. ": |cff999999OFF|r")
    end
end

-- Forward declarations
local RefreshPanelUI
local RefreshStatusHUD
local RefreshBlizzOptionsPanel
local ShowEnvBanner
local ShowQuestGoldToast
local UpdateMinimapPosition
local SelectTab

--------------------------------------------------------------------------------
-- 1. Movable Compact Floating Status HUD (276 x 120)
--------------------------------------------------------------------------------

local statusHUD = CreateFrame("Frame", "GSC_StatusHUD", UIParent)
statusHUD:SetSize(276, 120)
statusHUD:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -220, -285)
statusHUD:SetFrameStrata("MEDIUM")
statusHUD:SetClampedToScreen(true)
statusHUD:EnableMouse(true)
statusHUD:SetMovable(true)
statusHUD:RegisterForDrag("LeftButton")
ApplyBackdrop(statusHUD, 0.90, 0.25, 0.85, 0.55)
statusHUD:Hide()

statusHUD:SetScript("OnDragStart", function(self)
    if GlobalScalingUIDB and GlobalScalingUIDB.lockHUD then return end
    self:StartMoving()
end)

statusHUD:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    local pt, _, relPt, x, y = self:GetPoint()
    if GlobalScalingUIDB then
        GlobalScalingUIDB.hudPoint = { pt, "UIParent", relPt, math.floor(x + 0.5), math.floor(y + 0.5) }
    end
end)

UI.hudHeader = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontNormal")
UI.hudHeader:SetPoint("TOPLEFT", 10, -8)
UI.hudHeader:SetPoint("TOPRIGHT", -24, -8)
UI.hudHeader:SetJustifyH("LEFT")
UI.hudHeader:SetText("|cff33ff99Global Scaling|r")

do
    local hudCloseBtn = CreateFrame("Button", nil, statusHUD, "UIPanelCloseButton")
    hudCloseBtn:SetSize(20, 20)
    hudCloseBtn:SetPoint("TOPRIGHT", -2, -2)
    hudCloseBtn:SetScript("OnClick", function()
        GS.demoMode = false
        if GlobalScalingUIDB then GlobalScalingUIDB.showHUD = false end
        statusHUD:Hide()
        if RefreshPanelUI then RefreshPanelUI() end
        if RefreshBlizzOptionsPanel then RefreshBlizzOptionsPanel() end
    end)

    UI.hudLine1 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine1:SetPoint("TOPLEFT", 10, -27)
    UI.hudLine1:SetPoint("TOPRIGHT", -10, -27)
    UI.hudLine1:SetJustifyH("LEFT")

    UI.hudLine2 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine2:SetPoint("TOPLEFT", 10, -43)
    UI.hudLine2:SetPoint("TOPRIGHT", -10, -43)
    UI.hudLine2:SetJustifyH("LEFT")

    UI.hudLine3 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine3:SetPoint("TOPLEFT", 10, -59)
    UI.hudLine3:SetPoint("TOPRIGHT", -10, -59)
    UI.hudLine3:SetJustifyH("LEFT")

    UI.hudLine4 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    UI.hudLine4:SetPoint("TOPLEFT", 10, -76)
    UI.hudLine4:SetPoint("TOPRIGHT", -10, -76)
    UI.hudLine4:SetJustifyH("LEFT")

    UI.hudPanelBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    UI.hudPanelBtn:SetSize(58, 19)
    UI.hudPanelBtn:SetPoint("BOTTOMLEFT", 8, 7)
    UI.hudPanelBtn:SetText("Panel")

    local hudUpdateBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    hudUpdateBtn:SetSize(64, 19)
    hudUpdateBtn:SetPoint("LEFT", UI.hudPanelBtn, "RIGHT", 4, 0)
    hudUpdateBtn:SetText("Update")
    hudUpdateBtn:SetScript("OnClick", function() SendServerCmd(".gscaling update") end)

    local hudSizesBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    hudSizesBtn:SetSize(56, 19)
    hudSizesBtn:SetPoint("LEFT", hudUpdateBtn, "RIGHT", 4, 0)
    hudSizesBtn:SetText("Sizes")
    hudSizesBtn:SetScript("OnClick", function() SelectTab(4); GSC_MainPanel:Show() end)

    UI.hudQuickPromoteBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    UI.hudQuickPromoteBtn:SetSize(70, 19)
    UI.hudQuickPromoteBtn:SetPoint("LEFT", hudSizesBtn, "RIGHT", 4, 0)
    UI.hudQuickPromoteBtn:SetText("Promote")
    UI.hudQuickPromoteBtn:SetScript("OnClick", function()
        if GS.promote.zoneCount > 0 or GS.promote.dynOn then
            SendServerCmd(".gscaling promote clear")
        else
            SendServerCmd(".gscaling promote area 150 both")
        end
    end)
end

RefreshStatusHUD = function()
    if not (GlobalScalingUIDB and GlobalScalingUIDB.showHUD) and not GS.demoMode then
        statusHUD:Hide()
        return
    end

    statusHUD:Show()

    local stateTag = GS.state.enable and "|cff40ff80ON|r" or "|cffff4444OFF|r"
    if GS.state.enable then
        statusHUD:SetBackdropBorderColor(0.25, 0.85, 0.55, 0.92)
    else
        statusHUD:SetBackdropBorderColor(0.85, 0.30, 0.30, 0.92)
    end
    UI.hudHeader:SetText("|cff33ff99Global Scaling:|r " .. stateTag .. (GS.demoMode and " |cffffd700(Preview)|r" or ""))

    local e = GS.env
    local s = GS.state
    local zone = GetRealZoneText() or ("Map #" .. tostring(e.mapId))
    local envName = ENV_LABELS[e.envType] or "World"
    if e.isExcluded then
        UI.hudLine1:SetText(string.format("%s |cffff6666(Excluded Map)|r", zone))
    elseif not e.isActiveHere then
        UI.hudLine1:SetText(string.format("%s |cff999999(%s — Paused)|r", zone, envName))
    else
        UI.hudLine1:SetText(string.format("%s |cff99ccff(%s)|r", zone, envName))
    end

    local statStr = string.format("%.2fx", s.multGen or 1.0)
    if math.abs((s.multHP or 1.0) - 1.0) > 0.01 or math.abs((s.multDmg or 1.0) - 1.0) > 0.01 then
        statStr = string.format("HP %.2fx / Dmg %.2fx", s.multHP or 1.0, s.multDmg or 1.0)
    end
    UI.hudLine2:SetText(string.format("Base Level: |cffffd700%d|r (%s) | %s", e.effBaseLvl or 80, e.lvlSource or "Fixed", statStr))

    local p = GS.promote
    local promoParts = {}
    if p.dynOn and p.trash then table.insert(promoParts, "Trash -> Elite") end
    if p.dynOn and p.elite then table.insert(promoParts, "Elite -> Boss") end
    if p.zoneCount > 0 then table.insert(promoParts, tostring(p.zoneCount) .. " Area(s)") end
    if #promoParts > 0 then
        UI.hudLine3:SetText("|cffffaa33Promote:|r " .. table.concat(promoParts, ", "))
        UI.hudQuickPromoteBtn:SetText("Clear")
    else
        UI.hudLine3:SetText("|cff888888Dynamic Rank Promotion: OFF|r")
        UI.hudQuickPromoteBtn:SetText("Promote")
    end

    local t = GS.target
    if t.valid and UnitExists("target") then
        UI.hudLine4:SetText(string.format("|cffffffffTarget:|r Lv %d -> %d | HP %.1fx | Scale %.2fx",
            t.nativeLvl, t.liveLvl, t.hpMult * t.intHp, t.scale))
    else
        UI.hudLine4:SetText(string.format("|cffaaaaaaQuest XP: %s  |  Loot Gold: %s (max %.0fx)|r",
            s.qXpOn and "ON" or "OFF", s.goldOn and "ON" or "OFF", s.goldMaxR or 20))
    end
end

--------------------------------------------------------------------------------
-- 2. Discreet Zone Entry Banner & Scaled Quest Gold Toast
--------------------------------------------------------------------------------

local envBanner = CreateFrame("Frame", "GSC_EnvBanner", UIParent)
envBanner:SetSize(410, 48)
envBanner:SetPoint("TOP", UIParent, "TOP", 0, -118)
envBanner:SetFrameStrata("MEDIUM")
ApplyBackdrop(envBanner, 0.88, 0.25, 0.85, 0.55)
envBanner:Hide()

UI.envBannerTitle = envBanner:CreateFontString(nil, "OVERLAY", "GameFontNormal")
UI.envBannerTitle:SetPoint("TOP", 0, -7)

UI.envBannerSub = envBanner:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
UI.envBannerSub:SetPoint("BOTTOM", 0, 8)

envBanner.hideAt = 0

ShowEnvBanner = function()
    if not GlobalScalingUIDB or not GlobalScalingUIDB.showEnvBanner then return end
    local e = GS.env
    if e.envType ~= 1 and e.envType ~= 2 then return end

    local zone = GetRealZoneText() or ("Map #" .. tostring(e.mapId))
    local diffStr = GetDiffLabel(e.envType, e.diff)
    UI.envBannerTitle:SetText("|cff33ff99[Global Scaling]|r " .. zone .. (diffStr ~= "" and (" (" .. diffStr .. ")") or ""))

    if e.isExcluded then
        UI.envBannerSub:SetText("|cffff6666Map excluded from Global Scaling.|r")
    elseif not e.isActiveHere then
        UI.envBannerSub:SetText("|cffaaaaaaScaling inactive for this instance.|r")
    else
        local extra = ""
        if e.instLeaderName ~= "" and e.instLeaderLvl > 0 then
            extra = string.format("  |  Leader: %s (Level %d)", e.instLeaderName, e.instLeaderLvl)
        end
        UI.envBannerSub:SetText(string.format("Base Level |cffffd700%d|r (%s)  |  General %.2fx%s",
            e.effBaseLvl, e.lvlSource, GS.state.multGen, extra))
    end

    envBanner.hideAt = GetTime() + 5.5
    envBanner:SetAlpha(1.0)
    envBanner:Show()
end

local questToast = CreateFrame("Button", "GSC_QuestGoldToast", UIParent)
questToast:SetSize(296, 48)
questToast:SetPoint("TOP", UIParent, "TOP", 0, -174)
questToast:SetFrameStrata("HIGH")
questToast:EnableMouse(true)
ApplyBackdrop(questToast, 0.94, 1.0, 0.82, 0.15)
questToast:Hide()

do
    local qtIcon = questToast:CreateTexture(nil, "ARTWORK")
    qtIcon:SetSize(32, 32)
    qtIcon:SetPoint("LEFT", 8, 0)
    qtIcon:SetTexture("Interface\\Icons\\INV_Misc_Coin_02")

    local qtTitle = questToast:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    qtTitle:SetPoint("TOPLEFT", qtIcon, "TOPRIGHT", 8, -2)
    qtTitle:SetText("|cffffd700Scaled Max-Level Quest Bonus|r")

    UI.qtBody = questToast:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
    UI.qtBody:SetPoint("BOTTOMLEFT", qtIcon, "BOTTOMRIGHT", 8, 2)
    UI.qtBody:SetText("+0g 0s 0c")
end

questToast.hideAt = 0
questToast:SetScript("OnClick", function(self) self:Hide() end)

ShowQuestGoldToast = function(questId, bonusCopper)
    if not GlobalScalingUIDB or not GlobalScalingUIDB.showQuestToasts then return end
    UI.qtBody:SetText("+" .. FormatCopper(bonusCopper) .. ((questId and questId > 0) and ("  |cff999999(Quest #" .. tostring(questId) .. ")|r") or ""))
    questToast.hideAt = GetTime() + 6.0
    questToast:SetAlpha(1.0)
    questToast:Show()
    SafePlaySound("LOOTWINDOWCOINSOUND")
end

--------------------------------------------------------------------------------
-- 3. Main Control Panel (540 x 560 | 7 Full-Name Tabs, Zero Overflow)
--------------------------------------------------------------------------------

local panel = CreateFrame("Frame", "GSC_MainPanel", UIParent)
panel:SetSize(540, 560)
panel:SetPoint("CENTER", UIParent, "CENTER", 0, 0)
panel:SetFrameStrata("DIALOG")
panel:SetClampedToScreen(true)
panel:EnableMouse(true)
panel:SetMovable(true)
panel:RegisterForDrag("LeftButton")
ApplyBackdrop(panel, 0.95, 0.25, 0.80, 0.55)
panel:Hide()
tinsert(UISpecialFrames, "GSC_MainPanel")

panel:SetScript("OnDragStart", function(self) self:StartMoving() end)
panel:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    local pt, _, relPt, x, y = self:GetPoint()
    if GlobalScalingUIDB then
        GlobalScalingUIDB.panelPoint = { pt, "UIParent", relPt, math.floor(x + 0.5), math.floor(y + 0.5) }
    end
end)

do
    local panelTitle = panel:CreateFontString(nil, "OVERLAY", "GameFontNormalLarge")
    panelTitle:SetPoint("TOPLEFT", 14, -12)
    panelTitle:SetText("|cff33ff99Global Scaling Control Panel|r  |cff888888v2.3.0|r")

    UI.panelSyncLabel = panel:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.panelSyncLabel:SetPoint("TOPRIGHT", -34, -15)
    UI.panelSyncLabel:SetText("|cffffaa00Syncing...|r")

    local panelCloseBtn = CreateFrame("Button", nil, panel, "UIPanelCloseButton")
    panelCloseBtn:SetPoint("TOPRIGHT", -4, -4)
end

local activeTab   = 1
local tabContents = {}
local tabButtons  = {}

SelectTab = function(idx)
    activeTab = idx
    for i = 1, 7 do
        if tabContents[i] then
            if i == idx then tabContents[i]:Show() else tabContents[i]:Hide() end
        end
        if tabButtons[i] then
            if i == idx then tabButtons[i]:Disable() else tabButtons[i]:Enable() end
        end
    end
    if RefreshPanelUI then RefreshPanelUI() end
end

do
    local tabNames = { "Overview", "Scaling", "Tuning", "Sizes", "Target", "Promote", "Options" }
    for i = 1, 7 do
        local tb = CreateFrame("Button", nil, panel, "UIPanelButtonTemplate")
        tb:SetSize(71, 22)
        tb:SetPoint("TOPLEFT", 10 + (i - 1) * 75, -36)
        tb:SetText(tabNames[i])
        tb:SetScript("OnClick", function() SelectTab(i) end)
        tabButtons[i] = tb

        local content = CreateFrame("Frame", nil, panel)
        content:SetPoint("TOPLEFT", 12, -64)
        content:SetPoint("BOTTOMRIGHT", -12, 12)
        content:Hide()
        tabContents[i] = content
    end
end

UI.hudPanelBtn:SetScript("OnClick", function()
    if panel:IsShown() then panel:Hide() else RefreshPanelUI(); SelectTab(activeTab); panel:Show() end
end)

--- TAB 1: Overview (Status Summary + Playstyle Presets + FollowPlayer & Instance Leader + Actions) ---
do
    local tab1 = tabContents[1]

    local ovBox = CreateFrame("Frame", nil, tab1)
    ovBox:SetPoint("TOPLEFT", 2, -2)
    ovBox:SetPoint("TOPRIGHT", -2, -2)
    ovBox:SetHeight(104)
    ApplyBackdrop(ovBox, 0.72, 0.20, 0.55, 0.45)

    local ovKeys = { "ovStatusLine", "ovZoneLine", "ovLevelsLine", "ovMultsLine", "ovRewardsLine", "ovVisualLine" }
    for idx, k in ipairs(ovKeys) do
        local fs = ovBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -7 - (idx - 1) * 15)
        fs:SetPoint("TOPRIGHT", -8, -7 - (idx - 1) * 15)
        fs:SetJustifyH("LEFT")
        UI[k] = fs
    end

    -- 1-Click Playstyle Presets
    local preHdr = tab1:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    preHdr:SetPoint("TOPLEFT", 4, -112)
    preHdr:SetText("Quick Playstyle Presets (Applies Live in RAM — Zero .conf Edits)")

    local playstylePresets = {
        { lbl = "Solo Leveling",     cmd = "solo_leveling", tip = "Follow Me + Quest XP ON + Loot Gold ON + 0.75x Health / 0.85x Damage & Spells." },
        { lbl = "Solo Endgame (80)", cmd = "solo_endgame",  tip = "Fixed Level 80 + Follow Off + 0.60x Health / 0.75x Damage & Spells for solo clears." },
        { lbl = "Group / Bots (80)", cmd = "group80",       tip = "Fixed Level 80 + All Multipliers at 1.0x (Standard 5-Man / Playerbots Baseline)." },
        { lbl = "Dynamic Leader",    cmd = "leader",        tip = "Follow Instance Leader ON + Quest XP ON + All Multipliers at 1.0x." },
        { lbl = "Hardcore (+50%)",   cmd = "hardcore",      tip = "Level 80 + 1.50x Health / 1.35x Damage & Spells for geared groups." },
        { lbl = "Native Blizzlike",  cmd = "blizzlike",     tip = "Fixed Level 0 (Native Levels) + Follow Off + All Multipliers 1.0x." },
    }
    for idx, pr in ipairs(playstylePresets) do
        local col = (idx - 1) % 3
        local row = math.floor((idx - 1) / 3)
        local b = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
        b:SetSize(166, 21)
        b:SetPoint("TOPLEFT", 4 + col * 172, -129 - row * 24)
        b:SetText(pr.lbl)
        b:SetScript("OnClick", function() SendServerCmd(".gscaling preset " .. pr.cmd) end)
        b:SetScript("OnEnter", function(self)
            GameTooltip:SetOwner(self, "ANCHOR_TOP")
            GameTooltip:AddLine(pr.lbl, 0.25, 1.0, 0.65)
            GameTooltip:AddLine(pr.tip, 1, 1, 1, true)
            GameTooltip:Show()
        end)
        b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    end

    -- Dynamic Level Tracking Box
    local flHeader = tab1:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    flHeader:SetPoint("TOPLEFT", 4, -183)
    flHeader:SetText("Dynamic Level Tracking (Follow Named Player & Instance Leader)")

    local flBox = CreateFrame("Frame", nil, tab1)
    flBox:SetPoint("TOPLEFT", 2, -199)
    flBox:SetPoint("TOPRIGHT", -2, -199)
    flBox:SetHeight(54)
    ApplyBackdrop(flBox, 0.72, 0.25, 0.45, 0.65)

    local flKeys = { "flNamedLine", "flScopeLine", "flLeaderLine" }
    for idx, k in ipairs(flKeys) do
        local fs = flBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -7 - (idx - 1) * 15)
        fs:SetPoint("TOPRIGHT", -8, -7 - (idx - 1) * 15)
        fs:SetJustifyH("LEFT")
        UI[k] = fs
    end

    local btnFollowMe = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowMe:SetSize(118, 22)
    btnFollowMe:SetPoint("TOPLEFT", 4, -259)
    btnFollowMe:SetText("Follow Me")
    btnFollowMe:SetScript("OnClick", function() SendServerCmd(".gscaling follow me") end)

    local btnFollowOff = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowOff:SetSize(118, 22)
    btnFollowOff:SetPoint("LEFT", btnFollowMe, "RIGHT", 6, 0)
    btnFollowOff:SetText("Stop Following")
    btnFollowOff:SetScript("OnClick", function() SendServerCmd(".gscaling follow off") end)

    UI.btnFollowLeader = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFollowLeader:SetSize(166, 22)
    UI.btnFollowLeader:SetPoint("LEFT", btnFollowOff, "RIGHT", 6, 0)
    UI.btnFollowLeader:SetScript("OnClick", function() SendServerCmd(".gscaling follow leader") end)

    local btnFollowStatus = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowStatus:SetSize(88, 22)
    btnFollowStatus:SetPoint("LEFT", UI.btnFollowLeader, "RIGHT", 6, 0)
    btnFollowStatus:SetText("Chat Status")
    btnFollowStatus:SetScript("OnClick", function() SendServerCmd(".gscaling follow status") end)

    local followNameLabel = tab1:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    followNameLabel:SetPoint("TOPLEFT", 6, -290)
    followNameLabel:SetText("Player Name:")

    UI.followNameBox = CreateFrame("EditBox", "GSC_FollowNameBox", tab1, "InputBoxTemplate")
    UI.followNameBox:SetSize(198, 20)
    UI.followNameBox:SetPoint("LEFT", followNameLabel, "RIGHT", 8, 0)
    UI.followNameBox:SetAutoFocus(false)
    UI.followNameBox:SetMaxLetters(24)
    UI.followNameBox:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)

    local btnFollowName = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowName:SetSize(106, 21)
    btnFollowName:SetPoint("LEFT", UI.followNameBox, "RIGHT", 6, 0)
    btnFollowName:SetText("Follow Player")
    btnFollowName:SetScript("OnClick", function()
        local nm = string.gsub(UI.followNameBox:GetText() or "", "^%s*(.-)%s*$", "%1")
        if nm ~= "" then SendServerCmd(".gscaling follow " .. nm)
        else PrintMsg("Enter a player name or click 'Use Target'.") end
    end)

    local btnFollowTarget = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowTarget:SetSize(104, 21)
    btnFollowTarget:SetPoint("LEFT", btnFollowName, "RIGHT", 6, 0)
    btnFollowTarget:SetText("Use Target")
    btnFollowTarget:SetScript("OnClick", function()
        if UnitExists("target") and UnitIsPlayer("target") then
            local nm = UnitName("target")
            if nm and nm ~= "" then UI.followNameBox:SetText(nm); SendServerCmd(".gscaling follow " .. nm) end
        else PrintMsg("Target a player first.") end
    end)

    -- Follow Scope Toggles (Full Readable Names)
    UI.btnFpOW = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpOW:SetSize(124, 21)
    UI.btnFpOW:SetPoint("TOPLEFT", 4, -315)
    UI.btnFpOW:SetScript("OnClick", function() SendServerCmd(".gscaling set fpow") end)

    UI.btnFpDun = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpDun:SetSize(124, 21)
    UI.btnFpDun:SetPoint("LEFT", UI.btnFpOW, "RIGHT", 4, 0)
    UI.btnFpDun:SetScript("OnClick", function() SendServerCmd(".gscaling set fpdun") end)

    UI.btnFpRaid = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpRaid:SetSize(124, 21)
    UI.btnFpRaid:SetPoint("LEFT", UI.btnFpDun, "RIGHT", 4, 0)
    UI.btnFpRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set fpraid") end)

    UI.btnFpOnlyAround = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpOnlyAround:SetSize(124, 21)
    UI.btnFpOnlyAround:SetPoint("LEFT", UI.btnFpRaid, "RIGHT", 4, 0)
    UI.btnFpOnlyAround:SetScript("OnClick", function() SendServerCmd(".gscaling set fponlyaround") end)

    UI.btnFpFallback = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpFallback:SetSize(156, 21)
    UI.btnFpFallback:SetPoint("TOPLEFT", 4, -340)
    UI.btnFpFallback:SetScript("OnClick", function() SendServerCmd(".gscaling set fpfallback") end)

    UI.btnIlPrio = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnIlPrio:SetSize(156, 21)
    UI.btnIlPrio:SetPoint("LEFT", UI.btnFpFallback, "RIGHT", 6, 0)
    UI.btnIlPrio:SetScript("OnClick", function() SendServerCmd(".gscaling set ilprio") end)

    local fpRadLbl = tab1:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    fpRadLbl:SetPoint("LEFT", UI.btnIlPrio, "RIGHT", 10, 0)
    fpRadLbl:SetText("Radius (yd):")

    local function SubmitFpRadius()
        local r = ParseInputNumber(UI.fpRadBox, 20, 1000, true)
        if r then SendServerCmd(".gscaling set fpradius " .. tostring(r)) end
    end
    UI.fpRadBox = CreateNumericBox(tab1, "GSC_FpRadiusBox", 48, 4, SubmitFpRadius)
    UI.fpRadBox:SetPoint("LEFT", fpRadLbl, "RIGHT", 6, 0)

    local btnFpRadSet = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFpRadSet:SetSize(48, 20)
    btnFpRadSet:SetPoint("LEFT", UI.fpRadBox, "RIGHT", 4, 0)
    btnFpRadSet:SetText("Apply")
    btnFpRadSet:SetScript("OnClick", SubmitFpRadius)

    -- Quick Actions
    local actHeader = tab1:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    actHeader:SetPoint("TOPLEFT", 4, -372)
    actHeader:SetText("Quick Scaling Actions")

    UI.btnToggleMod1 = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnToggleMod1:SetSize(166, 22)
    UI.btnToggleMod1:SetPoint("TOPLEFT", 4, -390)
    UI.btnToggleMod1:SetScript("OnClick", function() SendServerCmd(".gscaling toggle") end)

    local btnUpdateNear = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnUpdateNear:SetSize(166, 22)
    btnUpdateNear:SetPoint("LEFT", UI.btnToggleMod1, "RIGHT", 6, 0)
    btnUpdateNear:SetText("Update Nearby Mobs")
    btnUpdateNear:SetScript("OnClick", function() SendServerCmd(".gscaling update") end)

    UI.btnExclMap1 = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnExclMap1:SetSize(166, 22)
    UI.btnExclMap1:SetPoint("LEFT", btnUpdateNear, "RIGHT", 6, 0)
    UI.btnExclMap1:SetScript("OnClick", function() SendServerCmd(".gscaling set excludemap") end)

    local btnShowHUD = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnShowHUD:SetSize(166, 22)
    btnShowHUD:SetPoint("TOPLEFT", 4, -418)
    btnShowHUD:SetText("Toggle Floating HUD")
    btnShowHUD:SetScript("OnClick", function()
        if GlobalScalingUIDB then GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD end
        RefreshStatusHUD(); RefreshPanelUI()
    end)

    local btnModInfo = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnModInfo:SetSize(166, 22)
    btnModInfo:SetPoint("LEFT", btnShowHUD, "RIGHT", 6, 0)
    btnModInfo:SetText("Print Module Info")
    btnModInfo:SetScript("OnClick", function() SendServerCmd(".gscaling info") end)

    local btnReloadCfg = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnReloadCfg:SetSize(166, 22)
    btnReloadCfg:SetPoint("LEFT", btnModInfo, "RIGHT", 6, 0)
    btnReloadCfg:SetText("Restore .conf Defaults")
    btnReloadCfg:SetScript("OnClick", function() SendServerCmd(".reload config") end)
end

--- TAB 2: Scaling (Fixed Levels + Independent Global Stat Multipliers + Environments + Quest XP & Loot Gold) ---
do
    local tab2 = tabContents[2]

    -- Section 1: Fixed Base Levels
    local lvlHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    lvlHdr:SetPoint("TOPLEFT", 4, -2)
    lvlHdr:SetText("Fixed Base Levels (0 = Native Level, Upward-Only)")

    local function MakeLevelControl(xPos, label, boxX, boxName, uiKey, cmdKey)
        local lbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        lbl:SetPoint("TOPLEFT", xPos, -24)
        lbl:SetText(label)

        local function Submit()
            local v = ParseInputNumber(UI[uiKey], 0, 255, true)
            if v ~= nil then SendServerCmd(".gscaling set " .. cmdKey .. " " .. tostring(v)) end
        end

        local eb = CreateNumericBox(tab2, boxName, 38, 3, Submit)
        eb:SetPoint("TOPLEFT", boxX, -20)
        UI[uiKey] = eb

        local btn = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        btn:SetSize(46, 19)
        btn:SetPoint("LEFT", eb, "RIGHT", 4, 0)
        btn:SetText("Apply")
        btn:SetScript("OnClick", Submit)
    end

    MakeLevelControl(4,   "Overworld:", 74,  "GSC_CfgOwLvl",   "cfgOwLvlBox",   "owlevel")
    MakeLevelControl(180, "Dungeon:",   242, "GSC_CfgDunLvl",  "cfgDunLvlBox",  "dunlevel")
    MakeLevelControl(350, "Raid:",      394, "GSC_CfgRaidLvl", "cfgRaidLvlBox", "raidlevel")

    local lvlPresets = {
        { label = "All: Native (0)",  val = 0  },
        { label = "All: Vanilla (60)",val = 60 },
        { label = "All: TBC (70)",    val = 70 },
        { label = "All: WotLK (80)",  val = 80 },
    }
    for i, def in ipairs(lvlPresets) do
        local b = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        b:SetSize(124, 20)
        b:SetPoint("TOPLEFT", 4 + (i - 1) * 128, -46)
        b:SetText(def.label)
        b:SetScript("OnClick", function() SendServerCmd(".gscaling set alllevels " .. tostring(def.val)) end)
    end

    -- Section 2: Independent Global Stat Multipliers (General, Overworld, HP, Damage, Spell)
    local multHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    multHdr:SetPoint("TOPLEFT", 4, -74)
    multHdr:SetText("Global & Independent Stat Multipliers (Press Enter or Click Apply)")

    local function AddMultRow(rowIdx, yOff, label, stateKey, boxName, uiKey, cmdKey)
        local strip = tab2:CreateTexture(nil, "BACKGROUND")
        strip:SetPoint("TOPLEFT", 2, yOff + 5)
        strip:SetPoint("TOPRIGHT", -2, yOff + 5)
        strip:SetHeight(23)
        if (rowIdx % 2) == 0 then strip:SetTexture(0.12, 0.16, 0.20, 0.34)
        else strip:SetTexture(0.08, 0.10, 0.13, 0.18) end

        local lbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        lbl:SetPoint("TOPLEFT", 8, yOff)
        lbl:SetText(label)

        local function Submit()
            local v = ParseInputNumber(UI[uiKey], 0.05, 20.0, false)
            if v then SendServerCmd(string.format(".gscaling set %s %.2f", cmdKey, v)) end
        end

        local bMinus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        bMinus:SetSize(22, 19)
        bMinus:SetPoint("TOPLEFT", 130, yOff + 3)
        bMinus:SetText("-")
        bMinus:SetScript("OnClick", function()
            local nv = math.max(0.10, (GS.state[stateKey] or 1.0) - 0.10)
            SendServerCmd(string.format(".gscaling set %s %.2f", cmdKey, nv))
        end)

        local eb = CreateNumericBox(tab2, boxName, 46, 5, Submit)
        eb:SetPoint("LEFT", bMinus, "RIGHT", 6, 0)
        UI[uiKey] = eb

        local bPlus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        bPlus:SetSize(22, 19)
        bPlus:SetPoint("LEFT", eb, "RIGHT", 4, 0)
        bPlus:SetText("+")
        bPlus:SetScript("OnClick", function()
            local nv = math.min(20.0, (GS.state[stateKey] or 1.0) + 0.10)
            SendServerCmd(string.format(".gscaling set %s %.2f", cmdKey, nv))
        end)

        local bSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        bSet:SetSize(48, 19)
        bSet:SetPoint("LEFT", bPlus, "RIGHT", 4, 0)
        bSet:SetText("Apply")
        bSet:SetScript("OnClick", Submit)

        local presets = { 0.50, 0.75, 1.00, 1.50, 2.00 }
        for i, pv in ipairs(presets) do
            local pb = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
            pb:SetSize(42, 19)
            pb:SetPoint("TOPLEFT", 294 + (i - 1) * 44, yOff + 3)
            pb:SetText(string.format("%.2g", pv) .. "x")
            pb:SetScript("OnClick", function()
                SendServerCmd(string.format(".gscaling set %s %.2f", cmdKey, pv))
            end)
        end
    end

    AddMultRow(1, -96,  "General (All):",       "multGen",   "GSC_CfgMultGen",   "cfgMultGenBox",   "multgen")
    AddMultRow(2, -121, "Overworld Only:",      "multOW",    "GSC_CfgMultOW",    "cfgMultOWBox",    "multow")
    AddMultRow(3, -146, "Enemy Health:",        "multHP",    "GSC_CfgMultHP",    "cfgMultHPBox",    "multhp")
    AddMultRow(4, -171, "Enemy Melee Damage:",  "multDmg",   "GSC_CfgMultDmg",   "cfgMultDmgBox",   "multdmg")
    AddMultRow(5, -196, "Enemy Spells & DoTs:", "multSpell", "GSC_CfgMultSpell", "cfgMultSpellBox", "multspell")

    -- Elemental Armor-Bypass Compensation
    local emLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    emLbl:SetPoint("TOPLEFT", 4, -225)
    emLbl:SetText("Elemental Melee Mult:")

    local function SubmitElemM()
        local v = ParseInputNumber(UI.cfgElemMBox, 0.05, 5.0, false)
        if v then SendServerCmd(string.format(".gscaling set elemmelee %.2f", v)) end
    end
    UI.cfgElemMBox = CreateNumericBox(tab2, "GSC_CfgElemM", 46, 5, SubmitElemM)
    UI.cfgElemMBox:SetPoint("TOPLEFT", 146, -221)

    local btnEmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnEmSet:SetSize(48, 19)
    btnEmSet:SetPoint("LEFT", UI.cfgElemMBox, "RIGHT", 4, 0)
    btnEmSet:SetText("Apply")
    btnEmSet:SetScript("OnClick", SubmitElemM)

    local ewLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    ewLbl:SetPoint("TOPLEFT", 262, -225)
    ewLbl:SetText("Elemental Weapon:")

    local function SubmitElemW()
        local v = ParseInputNumber(UI.cfgElemWBox, 0.05, 5.0, false)
        if v then SendServerCmd(string.format(".gscaling set elemweapon %.2f", v)) end
    end
    UI.cfgElemWBox = CreateNumericBox(tab2, "GSC_CfgElemW", 46, 5, SubmitElemW)
    UI.cfgElemWBox:SetPoint("TOPLEFT", 386, -221)

    local btnEwSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnEwSet:SetSize(48, 19)
    btnEwSet:SetPoint("LEFT", UI.cfgElemWBox, "RIGHT", 4, 0)
    btnEwSet:SetText("Apply")
    btnEwSet:SetScript("OnClick", SubmitElemW)

    -- Section 3: Environments & Visual Portraits
    local envHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    envHdr:SetPoint("TOPLEFT", 4, -252)
    envHdr:SetText("Environments & Portrait Frames")

    UI.btnCfgDun = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgDun:SetSize(124, 22)
    UI.btnCfgDun:SetPoint("TOPLEFT", 4, -270)
    UI.btnCfgDun:SetScript("OnClick", function() SendServerCmd(".gscaling set dungeons") end)

    UI.btnCfgRaid = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgRaid:SetSize(124, 22)
    UI.btnCfgRaid:SetPoint("LEFT", UI.btnCfgDun, "RIGHT", 4, 0)
    UI.btnCfgRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set raids") end)

    UI.btnCfgBG = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgBG:SetSize(124, 22)
    UI.btnCfgBG:SetPoint("LEFT", UI.btnCfgRaid, "RIGHT", 4, 0)
    UI.btnCfgBG:SetScript("OnClick", function() SendServerCmd(".gscaling set bg") end)

    UI.btnCfgVisRank = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgVisRank:SetSize(124, 22)
    UI.btnCfgVisRank:SetPoint("LEFT", UI.btnCfgBG, "RIGHT", 4, 0)
    UI.btnCfgVisRank:SetScript("OnClick", function() SendServerCmd(".gscaling set visualrank") end)

    -- Section 4: Quest XP & Corpse Loot Gold Scaling
    local rewHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    rewHdr:SetPoint("TOPLEFT", 4, -302)
    rewHdr:SetText("Quest XP (QuestXP.dbc) & Corpse Loot Gold Scaling")

    UI.btnCfgQXP = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQXP:SetSize(166, 22)
    UI.btnCfgQXP:SetPoint("TOPLEFT", 4, -320)
    UI.btnCfgQXP:SetScript("OnClick", function() SendServerCmd(".gscaling set questxp") end)

    UI.btnCfgQMaxG = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQMaxG:SetSize(166, 22)
    UI.btnCfgQMaxG:SetPoint("LEFT", UI.btnCfgQXP, "RIGHT", 6, 0)
    UI.btnCfgQMaxG:SetScript("OnClick", function() SendServerCmd(".gscaling set questmaxgold") end)

    UI.btnCfgQVis = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQVis:SetSize(166, 22)
    UI.btnCfgQVis:SetPoint("LEFT", UI.btnCfgQMaxG, "RIGHT", 6, 0)
    UI.btnCfgQVis:SetScript("OnClick", function() SendServerCmd(".gscaling set questvisual") end)

    local qxmLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    qxmLbl:SetPoint("TOPLEFT", 4, -352)
    qxmLbl:SetText("Quest XP Multiplier:")

    local function SubmitQxpMult()
        local v = ParseInputNumber(UI.cfgQxpMultBox, 0.0, 20.0, false)
        if v ~= nil then SendServerCmd(string.format(".gscaling set questxpmult %.2f", v)) end
    end
    UI.cfgQxpMultBox = CreateNumericBox(tab2, "GSC_CfgQxpMult", 46, 5, SubmitQxpMult)
    UI.cfgQxpMultBox:SetPoint("TOPLEFT", 142, -348)

    local btnQxmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnQxmSet:SetSize(48, 19)
    btnQxmSet:SetPoint("LEFT", UI.cfgQxpMultBox, "RIGHT", 4, 0)
    btnQxmSet:SetText("Apply")
    btnQxmSet:SetScript("OnClick", SubmitQxpMult)

    local qgmLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    qgmLbl:SetPoint("TOPLEFT", 260, -352)
    qgmLbl:SetText("Max-Level Gold Mult:")

    local function SubmitQGoldMult()
        local v = ParseInputNumber(UI.cfgQGoldMultBox, 0.0, 20.0, false)
        if v ~= nil then SendServerCmd(string.format(".gscaling set questgoldmult %.2f", v)) end
    end
    UI.cfgQGoldMultBox = CreateNumericBox(tab2, "GSC_CfgQGoldMult", 46, 5, SubmitQGoldMult)
    UI.cfgQGoldMultBox:SetPoint("TOPLEFT", 398, -348)

    local btnQgmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnQgmSet:SetSize(48, 19)
    btnQgmSet:SetPoint("LEFT", UI.cfgQGoldMultBox, "RIGHT", 4, 0)
    btnQgmSet:SetText("Apply")
    btnQgmSet:SetScript("OnClick", SubmitQGoldMult)

    UI.btnCfgGold = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgGold:SetSize(188, 22)
    UI.btnCfgGold:SetPoint("TOPLEFT", 4, -378)
    UI.btnCfgGold:SetScript("OnClick", function() SendServerCmd(".gscaling set gold") end)

    local gmrLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    gmrLbl:SetPoint("LEFT", UI.btnCfgGold, "RIGHT", 18, 0)
    gmrLbl:SetText("Gold Maximum Ratio:")

    local function SubmitGoldMaxR()
        local v = ParseInputNumber(UI.cfgGoldMaxRBox, 1.0, 100.0, false)
        if v then SendServerCmd(string.format(".gscaling set goldmaxratio %.1f", v)) end
    end
    UI.cfgGoldMaxRBox = CreateNumericBox(tab2, "GSC_CfgGoldMaxR", 48, 5, SubmitGoldMaxR)
    UI.cfgGoldMaxRBox:SetPoint("LEFT", gmrLbl, "RIGHT", 8, 0)

    local btnGmrSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnGmrSet:SetSize(52, 20)
    btnGmrSet:SetPoint("LEFT", UI.cfgGoldMaxRBox, "RIGHT", 4, 0)
    btnGmrSet:SetText("Apply")
    btnGmrSet:SetScript("OnClick", SubmitGoldMaxR)

    local cfgFoot = tab2:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    cfgFoot:SetPoint("TOPLEFT", 4, -414)
    cfgFoot:SetWidth(354)
    cfgFoot:SetJustifyH("LEFT")
    cfgFoot:SetText("All settings update live in server RAM without touching mod_global_scaling.conf. Click 'Restore .conf' anytime to revert.")

    local btnRestoreConf = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnRestoreConf:SetSize(134, 22)
    btnRestoreConf:SetPoint("TOPRIGHT", -4, -414)
    btnRestoreConf:SetText("Restore .conf")
    btnRestoreConf:SetScript("OnClick", function() SendServerCmd(".reload config") end)
end

--- TAB 3: Tuning (Live Overworld / Current Instance Ranks + Expansion Multipliers & Spell Exponents) ---
do
    local tab3 = tabContents[3]

    local rkHdr = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    rkHdr:SetPoint("TOPLEFT", 4, -2)
    rkHdr:SetText("Live Rank Multipliers (Health / Damage / Spell & DoT)")

    UI.btnTuneRankMode = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
    UI.btnTuneRankMode:SetSize(226, 20)
    UI.btnTuneRankMode:SetPoint("TOPRIGHT", -4, 0)
    UI.btnTuneRankMode:SetScript("OnClick", function()
        GS.tuneRankMode = (GS.tuneRankMode == 0) and 1 or 0
        RefreshPanelUI()
    end)

    UI.rankStatusLbl = tab3:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.rankStatusLbl:SetPoint("TOPLEFT", 4, -23)
    UI.rankStatusLbl:SetPoint("TOPRIGHT", -4, -23)
    UI.rankStatusLbl:SetJustifyH("LEFT")

    -- Table Headers
    local colHdrs = { { x = 8, t = "Rank Category" }, { x = 148, t = "Health" }, { x = 272, t = "Damage" }, { x = 396, t = "Spell / DoT" } }
    for _, ch in ipairs(colHdrs) do
        local fs = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
        fs:SetPoint("TOPLEFT", ch.x, -42)
        fs:SetText(ch.t)
    end

    UI.rankRowLbls  = {}
    UI.rankBoxes    = {}
    for rIdx = 0, 3 do
        local yOff = -62 - rIdx * 28
        local strip = tab3:CreateTexture(nil, "BACKGROUND")
        strip:SetPoint("TOPLEFT", 2, yOff + 5)
        strip:SetPoint("TOPRIGHT", -2, yOff + 5)
        strip:SetHeight(24)
        if (rIdx % 2) == 0 then strip:SetTexture(0.12, 0.16, 0.20, 0.34)
        else strip:SetTexture(0.08, 0.10, 0.13, 0.18) end

        local rLbl = tab3:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        rLbl:SetPoint("TOPLEFT", 8, yOff)
        rLbl:SetWidth(132)
        rLbl:SetJustifyH("LEFT")
        UI.rankRowLbls[rIdx] = rLbl
        UI.rankBoxes[rIdx] = {}

        local statDefs = { { key = "hp", x = 144 }, { key = "dmg", x = 268 }, { key = "spell", x = 392 } }
        for _, sd in ipairs(statDefs) do
            local function SubmitRk()
                local v = ParseInputNumber(UI.rankBoxes[rIdx][sd.key], 0.05, 50.0, false)
                if v then
                    local prefix = (GS.tuneRankMode == 1) and "inst" or "ow"
                    SendServerCmd(string.format(".gscaling set %s%d%s %.2f", prefix, rIdx, sd.key, v))
                end
            end
            local eb = CreateNumericBox(tab3, "GSC_Rk_" .. rIdx .. "_" .. sd.key, 48, 5, SubmitRk)
            eb:SetPoint("TOPLEFT", sd.x, yOff + 4)
            UI.rankBoxes[rIdx][sd.key] = eb

            local b = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
            b:SetSize(44, 18)
            b:SetPoint("LEFT", eb, "RIGHT", 4, 0)
            b:SetText("Apply")
            b:SetScript("OnClick", SubmitRk)
        end
    end

    -- Section 2: Expansion Multipliers & Spell Exponents (Vanilla / TBC / WotLK)
    local expHdr = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    expHdr:SetPoint("TOPLEFT", 4, -184)
    expHdr:SetText("Expansion Overworld Multipliers & Spell Exponents")

    local expColHdrs = {
        { x = 8,   t = "Expansion" },
        { x = 100, t = "Health" },
        { x = 202, t = "Damage" },
        { x = 304, t = "Spell / DoT" },
        { x = 408, t = "Spell Exp." },
    }
    for _, ch in ipairs(expColHdrs) do
        local fs = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
        fs:SetPoint("TOPLEFT", ch.x, -204)
        fs:SetText(ch.t)
    end

    UI.expBoxes = {}
    local expNames = { [0] = "|cffffd700Vanilla|r", [1] = "|cff40ff80Burning Crusade|r", [2] = "|cff66ccffWrath (WotLK)|r" }
    for eIdx = 0, 2 do
        local yOff = -224 - eIdx * 28
        local strip = tab3:CreateTexture(nil, "BACKGROUND")
        strip:SetPoint("TOPLEFT", 2, yOff + 5)
        strip:SetPoint("TOPRIGHT", -2, yOff + 5)
        strip:SetHeight(24)
        if (eIdx % 2) == 0 then strip:SetTexture(0.12, 0.16, 0.20, 0.34)
        else strip:SetTexture(0.08, 0.10, 0.13, 0.18) end

        local lbl = tab3:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        lbl:SetPoint("TOPLEFT", 8, yOff)
        lbl:SetWidth(90)
        lbl:SetJustifyH("LEFT")
        lbl:SetText(expNames[eIdx])

        UI.expBoxes[eIdx] = {}
        local cols = {
            { key = "hp",    cmd = "hp",    x = 98,  minV = 0.05, maxV = 20.0 },
            { key = "dmg",   cmd = "dmg",   x = 200, minV = 0.05, maxV = 20.0 },
            { key = "spell", cmd = "spell", x = 302, minV = 0.05, maxV = 20.0 },
            { key = "spExp", cmd = "spexp", x = 406, minV = 0.20, maxV = 3.00 },
        }
        for _, cd in ipairs(cols) do
            local function SubmitExp()
                local v = ParseInputNumber(UI.expBoxes[eIdx][cd.key], cd.minV, cd.maxV, false)
                if v then SendServerCmd(string.format(".gscaling set exp%d%s %.2f", eIdx, cd.cmd, v)) end
            end
            local eb = CreateNumericBox(tab3, "GSC_Exp_" .. eIdx .. "_" .. cd.key, 44, 5, SubmitExp)
            eb:SetPoint("TOPLEFT", cd.x, yOff + 4)
            UI.expBoxes[eIdx][cd.key] = eb

            local b = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
            b:SetSize(42, 18)
            b:SetPoint("LEFT", eb, "RIGHT", 3, 0)
            b:SetText("Apply")
            b:SetScript("OnClick", SubmitExp)
        end
    end

    local tuneTip = tab3:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    tuneTip:SetPoint("TOPLEFT", 4, -318)
    tuneTip:SetWidth(356)
    tuneTip:SetJustifyH("LEFT")
    tuneTip:SetText("Note: Editing 'Spell / DoT' automatically syncs Spell, DoT and Heal multipliers together. Instance Rank edits apply immediately to your current Map & Difficulty.")

    local bTuneRestore = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
    bTuneRestore:SetSize(134, 22)
    bTuneRestore:SetPoint("TOPRIGHT", -4, -318)
    bTuneRestore:SetText("Restore .conf")
    bTuneRestore:SetScript("OnClick", function() SendServerCmd(".reload config") end)
end

--- TAB 4: Visual Size Overrides Studio (Overworld 5-Rank, Instance Map, Target Creature & Size Presets) ---
do
    local tab4 = tabContents[4]

    local szHdr = tab4:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    szHdr:SetPoint("TOPLEFT", 4, -2)
    szHdr:SetText("Visual Size Overrides Studio (100% RAM-Only, Reversible)")

    -- Global Size Toggles
    UI.btnCfgSizeOW = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnCfgSizeOW:SetSize(166, 22)
    UI.btnCfgSizeOW:SetPoint("TOPLEFT", 4, -20)
    UI.btnCfgSizeOW:SetScript("OnClick", function() SendServerCmd(".gscaling set sizeow") end)

    UI.btnCfgSizeMap = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnCfgSizeMap:SetSize(166, 22)
    UI.btnCfgSizeMap:SetPoint("LEFT", UI.btnCfgSizeOW, "RIGHT", 6, 0)
    UI.btnCfgSizeMap:SetScript("OnClick", function() SendServerCmd(".gscaling set sizemaps") end)

    UI.btnCfgSizeFr = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnCfgSizeFr:SetSize(166, 22)
    UI.btnCfgSizeFr:SetPoint("LEFT", UI.btnCfgSizeMap, "RIGHT", 6, 0)
    UI.btnCfgSizeFr:SetScript("OnClick", function() SendServerCmd(".gscaling set sizefriendly") end)

    -- 1-Click Size Presets
    local spHdr = tab4:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    spHdr:SetPoint("TOPLEFT", 4, -48)
    spHdr:SetText("Quick Size Presets (Applies to All 4 Overworld Continents + Current Instance)")

    local szPresets = {
        { lbl = "Blizzlike (1.0x)", cmd = "blizzlike", tip = "Restores natural 1.0x visual scale across all ranks." },
        { lbl = "Heroic (1.5x)",    cmd = "heroic",    tip = "Overworld Trash 1.0x, Elites 1.4x, Bosses 1.5x | Instance 1.25x / 1.5x." },
        { lbl = "Epic (1.8x)",      cmd = "epic",      tip = "Overworld Trash 1.15x, Elites 1.55x, Bosses 1.8x | Instance 1.4x / 1.8x." },
        { lbl = "Titanic (2.2x)",   cmd = "titanic",   tip = "Overworld Trash 1.3x, Elites 1.8x, Bosses 2.2x | Instance 1.6x / 2.2x." },
        { lbl = "Compact (0.85x)",  cmd = "compact",   tip = "Slightly smaller trash (0.85x) for cleaner indoor camera visibility." },
    }
    for i, sp in ipairs(szPresets) do
        local b = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
        b:SetSize(98, 20)
        b:SetPoint("TOPLEFT", 4 + (i - 1) * 102, -64)
        b:SetText(sp.lbl)
        b:SetScript("OnClick", function() SendServerCmd(".gscaling size preset " .. sp.cmd) end)
        b:SetScript("OnEnter", function(self)
            GameTooltip:SetOwner(self, "ANCHOR_TOP")
            GameTooltip:AddLine(sp.lbl, 0.25, 1.0, 0.65)
            GameTooltip:AddLine(sp.tip, 1, 1, 1, true)
            GameTooltip:Show()
        end)
        b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    end

    -- Box 1: Overworld 5-Rank Sizes
    local owBox = CreateFrame("Frame", nil, tab4)
    owBox:SetPoint("TOPLEFT", 2, -92)
    owBox:SetPoint("TOPRIGHT", -2, -92)
    owBox:SetHeight(124)
    ApplyBackdrop(owBox, 0.72, 0.25, 0.65, 0.55)

    local owHdr = owBox:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    owHdr:SetPoint("TOPLEFT", 10, -8)
    owHdr:SetText("Overworld Continent Sizes (5 Ranks)")

    UI.btnContPick = CreateFrame("Button", nil, owBox, "UIPanelButtonTemplate")
    UI.btnContPick:SetSize(188, 20)
    UI.btnContPick:SetPoint("TOPRIGHT", -10, -6)
    UI.btnContPick:SetText("Target: All 4 Continents")
    UI.btnContPick:SetScript("OnClick", function(self)
        GS.contChoiceIdx = (GS.contChoiceIdx % #CONTINENT_CHOICES) + 1
        self:SetText("Target: " .. CONTINENT_CHOICES[GS.contChoiceIdx].label)
    end)

    UI.owSizeBoxes = {}
    local owRankFields = {
        { key = "owTrash",     lbl = "Normal / Trash:", x = 10,  y = -36, bx = 112 },
        { key = "owElite",     lbl = "Elite:",          x = 186, y = -36, bx = 236 },
        { key = "owRareElite", lbl = "Rare Elite:",     x = 324, y = -36, bx = 400 },
        { key = "owRare",      lbl = "Rare:",           x = 10,  y = -64, bx = 112 },
        { key = "owBoss",      lbl = "Skull Boss:",     x = 186, y = -64, bx = 266 },
    }
    for _, f in ipairs(owRankFields) do
        local fs = owBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", f.x, f.y)
        fs:SetText(f.lbl)
        local eb = CreateNumericBox(owBox, "GSC_Sz_" .. f.key, 48, 5)
        eb:SetPoint("TOPLEFT", f.bx, f.y + 4)
        UI.owSizeBoxes[f.key] = eb
    end

    local bApplyOwSz = CreateFrame("Button", nil, owBox, "UIPanelButtonTemplate")
    bApplyOwSz:SetSize(218, 21)
    bApplyOwSz:SetPoint("TOPLEFT", 10, -93)
    bApplyOwSz:SetText("Apply Overworld Sizes")
    bApplyOwSz:SetScript("OnClick", function()
        local cid = CONTINENT_CHOICES[GS.contChoiceIdx].id
        local t  = ParseInputNumber(UI.owSizeBoxes.owTrash,     0.25, 5.0, false) or 1.0
        local el = ParseInputNumber(UI.owSizeBoxes.owElite,     0.25, 5.0, false) or 1.0
        local re = ParseInputNumber(UI.owSizeBoxes.owRareElite, 0.25, 5.0, false) or 1.0
        local ra = ParseInputNumber(UI.owSizeBoxes.owRare,      0.25, 5.0, false) or 1.0
        local bo = ParseInputNumber(UI.owSizeBoxes.owBoss,      0.25, 5.0, false) or 1.0
        SendServerCmd(string.format(".gscaling size ow %s %.2f %.2f %.2f %.2f %.2f", cid, t, el, re, ra, bo))
    end)

    local bResetOwSz = CreateFrame("Button", nil, owBox, "UIPanelButtonTemplate")
    bResetOwSz:SetSize(188, 21)
    bResetOwSz:SetPoint("LEFT", bApplyOwSz, "RIGHT", 10, 0)
    bResetOwSz:SetText("Set Selected to 1.0x")
    bResetOwSz:SetScript("OnClick", function()
        local cid = CONTINENT_CHOICES[GS.contChoiceIdx].id
        SendServerCmd(string.format(".gscaling size ow %s 1.00 1.00 1.00 1.00 1.00", cid))
    end)

    -- Box 2: Current Dungeon / Raid Map Size
    local mpBox = CreateFrame("Frame", nil, tab4)
    mpBox:SetPoint("TOPLEFT", 2, -224)
    mpBox:SetPoint("TOPRIGHT", -2, -224)
    mpBox:SetHeight(78)
    ApplyBackdrop(mpBox, 0.72, 0.30, 0.55, 0.85)

    UI.mpSizeHdr = mpBox:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    UI.mpSizeHdr:SetPoint("TOPLEFT", 10, -8)
    UI.mpSizeHdr:SetText("Current Dungeon / Raid Instance Sizes")

    local mtLbl = mpBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    mtLbl:SetPoint("TOPLEFT", 10, -34)
    mtLbl:SetText("Trash Scale:")
    UI.mpTrashBox = CreateNumericBox(mpBox, "GSC_SzMpTrash", 48, 5)
    UI.mpTrashBox:SetPoint("TOPLEFT", 96, -30)

    local mbLbl = mpBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    mbLbl:SetPoint("TOPLEFT", 174, -34)
    mbLbl:SetText("Boss Scale:")
    UI.mpBossBox = CreateNumericBox(mpBox, "GSC_SzMpBoss", 48, 5)
    UI.mpBossBox:SetPoint("TOPLEFT", 254, -30)

    local bApplyMpSz = CreateFrame("Button", nil, mpBox, "UIPanelButtonTemplate")
    bApplyMpSz:SetSize(184, 21)
    bApplyMpSz:SetPoint("TOPRIGHT", -10, -30)
    bApplyMpSz:SetText("Apply to Current Map")
    bApplyMpSz:SetScript("OnClick", function()
        local t = ParseInputNumber(UI.mpTrashBox, 0.25, 5.0, false) or 1.0
        local b = ParseInputNumber(UI.mpBossBox,  0.25, 5.0, false) or 1.0
        SendServerCmd(string.format(".gscaling size map %.2f %.2f", t, b))
    end)

    local mpNote = mpBox:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    mpNote:SetPoint("TOPLEFT", 10, -58)
    mpNote:SetText("Updates SizeOverride.Maps[currentMapID] in RAM and immediately resizes creatures in the instance.")

    -- Box 3: Selected Creature Entry Size Override
    local tgBox = CreateFrame("Frame", nil, tab4)
    tgBox:SetPoint("TOPLEFT", 2, -310)
    tgBox:SetPoint("TOPRIGHT", -2, -310)
    tgBox:SetHeight(104)
    ApplyBackdrop(tgBox, 0.72, 0.85, 0.65, 0.25)

    UI.tgtSizeHdr = tgBox:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    UI.tgtSizeHdr:SetPoint("TOPLEFT", 10, -8)
    UI.tgtSizeHdr:SetText("Selected Creature Size Override (SizeOverride.Creatures)")

    local tsLbl = tgBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    tsLbl:SetPoint("TOPLEFT", 10, -34)
    tsLbl:SetText("Scale Multiplier (0.20 - 10.0):")

    local function SubmitTgtSize()
        local v = ParseInputNumber(UI.tgtSizeBox, 0.20, 10.0, false)
        if v then SendServerCmd(string.format(".gscaling size target %.2f", v)) end
    end
    UI.tgtSizeBox = CreateNumericBox(tgBox, "GSC_SzTgtBox", 54, 5, SubmitTgtSize)
    UI.tgtSizeBox:SetPoint("LEFT", tsLbl, "RIGHT", 8, 0)

    local bTgtSzApply = CreateFrame("Button", nil, tgBox, "UIPanelButtonTemplate")
    bTgtSzApply:SetSize(88, 20)
    bTgtSzApply:SetPoint("LEFT", UI.tgtSizeBox, "RIGHT", 6, 0)
    bTgtSzApply:SetText("Apply Size")
    bTgtSzApply:SetScript("OnClick", SubmitTgtSize)

    local bTgtSzClear = CreateFrame("Button", nil, tgBox, "UIPanelButtonTemplate")
    bTgtSzClear:SetSize(112, 20)
    bTgtSzClear:SetPoint("LEFT", bTgtSzApply, "RIGHT", 6, 0)
    bTgtSzClear:SetText("Clear Override")
    bTgtSzClear:SetScript("OnClick", function() SendServerCmd(".gscaling size target clear") end)

    -- Quick Scale Pills for Selected Creature
    local tgtScales = { 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0 }
    for i, sv in ipairs(tgtScales) do
        local b = CreateFrame("Button", nil, tgBox, "UIPanelButtonTemplate")
        b:SetSize(66, 20)
        b:SetPoint("TOPLEFT", 10 + (i - 1) * 70, -64)
        b:SetText(tostring(sv) .. "x")
        b:SetScript("OnClick", function() SendServerCmd(string.format(".gscaling size target %.2f", sv)) end)
    end

    local bSzRestore = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    bSzRestore:SetSize(144, 22)
    bSzRestore:SetPoint("TOPRIGHT", -4, -428)
    bSzRestore:SetText("Restore .conf")
    bSzRestore:SetScript("OnClick", function() SendServerCmd(".reload config") end)
end

--- TAB 5: Target Inspector & Live Target Overrides (Rank, Exclude, ForceBoss, CustomCreature) ---
do
    local tab5 = tabContents[5]

    local tgtHeader = tab5:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    tgtHeader:SetPoint("TOPLEFT", 4, -2)
    tgtHeader:SetText("Live Target Scaling Inspector")

    local btnInspectNow = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    btnInspectNow:SetSize(124, 18)
    btnInspectNow:SetPoint("TOPRIGHT", -114, 0)
    btnInspectNow:SetText("Inspect Target")
    btnInspectNow:SetScript("OnClick", function() SendServerCmd(".gscaling sync target") end)

    local btnChatStatus = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    btnChatStatus:SetSize(104, 18)
    btnChatStatus:SetPoint("TOPRIGHT", -4, 0)
    btnChatStatus:SetText("Print Status")
    btnChatStatus:SetScript("OnClick", function() SendServerCmd(".gscaling status") end)

    local tgtBox = CreateFrame("Frame", nil, tab5)
    tgtBox:SetPoint("TOPLEFT", 2, -20)
    tgtBox:SetPoint("TOPRIGHT", -2, -20)
    tgtBox:SetHeight(162)
    ApplyBackdrop(tgtBox, 0.72, 0.25, 0.55, 0.75)

    UI.tgtLines = {}
    for i = 1, 9 do
        local fs = tgtBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -7 - (i - 1) * 16)
        fs:SetPoint("TOPRIGHT", -8, -7 - (i - 1) * 16)
        fs:SetJustifyH("LEFT")
        UI.tgtLines[i] = fs
    end

    -- Per-GUID Rank Override
    local rankHeader = tab5:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    rankHeader:SetPoint("TOPLEFT", 4, -190)
    rankHeader:SetText("Live Target Rank Override (.gscaling setrank)")

    local rankBtnDefs = {
        { label = "Normal (0)",     cmd = "0" },
        { label = "Elite (1)",      cmd = "1" },
        { label = "Mini-Boss (2)",  cmd = "2" },
        { label = "Skull Boss (3)", cmd = "3" },
        { label = "Rare (4)",       cmd = "4" },
        { label = "Reset Native",   cmd = "reset" },
    }
    for idx, def in ipairs(rankBtnDefs) do
        local col = (idx - 1) % 3
        local row = math.floor((idx - 1) / 3)
        local b = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
        b:SetSize(166, 22)
        b:SetPoint("TOPLEFT", 4 + col * 172, -208 - row * 25)
        b:SetText(def.label)
        b:SetScript("OnClick", function()
            if not UnitExists("target") or UnitIsPlayer("target") then PrintMsg("Select a creature first."); return end
            SendServerCmd(".gscaling setrank " .. def.cmd)
        end)
    end

    -- Entry-Level Live Flags (Exclude / Force Boss / Open Size)
    local flgHdr = tab5:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    flgHdr:SetPoint("TOPLEFT", 4, -266)
    flgHdr:SetText("Selected Creature Entry Flags & Custom Stats Override")

    UI.btnTgtExcl = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    UI.btnTgtExcl:SetSize(166, 22)
    UI.btnTgtExcl:SetPoint("TOPLEFT", 4, -284)
    UI.btnTgtExcl:SetScript("OnClick", function() SendServerCmd(".gscaling target exclude") end)

    UI.btnTgtForceBoss = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    UI.btnTgtForceBoss:SetSize(166, 22)
    UI.btnTgtForceBoss:SetPoint("LEFT", UI.btnTgtExcl, "RIGHT", 6, 0)
    UI.btnTgtForceBoss:SetScript("OnClick", function() SendServerCmd(".gscaling target forceboss") end)

    local btnTgtSzTab = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    btnTgtSzTab:SetSize(166, 22)
    btnTgtSzTab:SetPoint("LEFT", UI.btnTgtForceBoss, "RIGHT", 6, 0)
    btnTgtSzTab:SetText("Edit Target Size...")
    btnTgtSzTab:SetScript("OnClick", function() SelectTab(4) end)

    -- Custom Creature Stat Override (Entry)
    local ccBox = CreateFrame("Frame", nil, tab5)
    ccBox:SetPoint("TOPLEFT", 2, -314)
    ccBox:SetPoint("TOPRIGHT", -2, -314)
    ccBox:SetHeight(76)
    ApplyBackdrop(ccBox, 0.72, 0.75, 0.55, 0.25)

    local ccHdr = ccBox:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    ccHdr:SetPoint("TOPLEFT", 10, -7)
    ccHdr:SetText("CustomCreature Override (Overrides all multipliers for this Creature Entry)")

    local l1 = ccBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    l1:SetPoint("TOPLEFT", 10, -29)
    l1:SetText("Base Level:")
    UI.ccLvlBox = CreateNumericBox(ccBox, "GSC_CcLvl", 40, 3)
    UI.ccLvlBox:SetPoint("LEFT", l1, "RIGHT", 5, 0)
    UI.ccLvlBox:SetText("83")

    local l2 = ccBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    l2:SetPoint("LEFT", UI.ccLvlBox, "RIGHT", 10, 0)
    l2:SetText("Health:")
    UI.ccHpBox = CreateNumericBox(ccBox, "GSC_CcHp", 46, 5)
    UI.ccHpBox:SetPoint("LEFT", l2, "RIGHT", 5, 0)
    UI.ccHpBox:SetText("10.0")

    local l3 = ccBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    l3:SetPoint("LEFT", UI.ccHpBox, "RIGHT", 10, 0)
    l3:SetText("Damage:")
    UI.ccDmgBox = CreateNumericBox(ccBox, "GSC_CcDmg", 46, 5)
    UI.ccDmgBox:SetPoint("LEFT", l3, "RIGHT", 5, 0)
    UI.ccDmgBox:SetText("2.0")

    local l4 = ccBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    l4:SetPoint("LEFT", UI.ccDmgBox, "RIGHT", 10, 0)
    l4:SetText("Spell:")
    UI.ccSpBox = CreateNumericBox(ccBox, "GSC_CcSp", 46, 5)
    UI.ccSpBox:SetPoint("LEFT", l4, "RIGHT", 5, 0)
    UI.ccSpBox:SetText("2.0")

    local bCcApply = CreateFrame("Button", nil, ccBox, "UIPanelButtonTemplate")
    bCcApply:SetSize(238, 20)
    bCcApply:SetPoint("TOPLEFT", 10, -50)
    bCcApply:SetText("Apply Custom Override to Target")
    bCcApply:SetScript("OnClick", function()
        local lv = ParseInputNumber(UI.ccLvlBox, 1, 255, true) or 83
        local hp = ParseInputNumber(UI.ccHpBox,  0.05, 100.0, false) or 10.0
        local dg = ParseInputNumber(UI.ccDmgBox, 0.05, 50.0, false) or 2.0
        local sp = ParseInputNumber(UI.ccSpBox,  0.05, 50.0, false) or 2.0
        SendServerCmd(string.format(".gscaling target custom %d %.2f %.2f %.2f", lv, hp, dg, sp))
    end)

    local bCcClear = CreateFrame("Button", nil, ccBox, "UIPanelButtonTemplate")
    bCcClear:SetSize(238, 20)
    bCcClear:SetPoint("LEFT", bCcApply, "RIGHT", 10, 0)
    bCcClear:SetText("Clear Custom Override")
    bCcClear:SetScript("OnClick", function() SendServerCmd(".gscaling target custom clear") end)

    local rankTip = tab5:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    rankTip:SetPoint("TOPLEFT", 4, -400)
    rankTip:SetWidth(506)
    rankTip:SetJustifyH("LEFT")
    rankTip:SetText("Tip: After changing a creature's rank, deselect and re-target it to refresh Blizzard's elite/boss portrait frame immediately.")
end

--- TAB 6: Dynamic Overworld Rank Promotion ---
do
    local tab6 = tabContents[6]

    local prHeader = tab6:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    prHeader:SetPoint("TOPLEFT", 4, -2)
    prHeader:SetText("Overworld Dynamic Rank Promotion (.gscaling promote)")

    local prBox = CreateFrame("Frame", nil, tab6)
    prBox:SetPoint("TOPLEFT", 2, -18)
    prBox:SetPoint("TOPRIGHT", -2, -18)
    prBox:SetHeight(54)
    ApplyBackdrop(prBox, 0.72, 0.75, 0.45, 0.20)

    local prKeys = { "prLine1", "prLine2", "prLine3" }
    for idx, k in ipairs(prKeys) do
        local fs = prBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -7 - (idx - 1) * 15)
        fs:SetPoint("TOPRIGHT", -8, -7 - (idx - 1) * 15)
        fs:SetJustifyH("LEFT")
        UI[k] = fs
    end

    UI.btnPrTrash = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrTrash:SetSize(166, 22)
    UI.btnPrTrash:SetPoint("TOPLEFT", 4, -78)
    UI.btnPrTrash:SetScript("OnClick", function() SendServerCmd(".gscaling promote trash") end)

    UI.btnPrElite = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrElite:SetSize(166, 22)
    UI.btnPrElite:SetPoint("LEFT", UI.btnPrTrash, "RIGHT", 6, 0)
    UI.btnPrElite:SetScript("OnClick", function() SendServerCmd(".gscaling promote elite") end)

    UI.btnPrCity = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrCity:SetSize(166, 22)
    UI.btnPrCity:SetPoint("LEFT", UI.btnPrElite, "RIGHT", 6, 0)
    UI.btnPrCity:SetScript("OnClick", function() SendServerCmd(".gscaling promote city") end)

    UI.btnPrDun = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrDun:SetSize(166, 21)
    UI.btnPrDun:SetPoint("TOPLEFT", 4, -104)
    UI.btnPrDun:SetScript("OnClick", function() SendServerCmd(".gscaling set prdun") end)

    UI.btnPrRaid = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrRaid:SetSize(166, 21)
    UI.btnPrRaid:SetPoint("LEFT", UI.btnPrDun, "RIGHT", 6, 0)
    UI.btnPrRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set prraid") end)

    UI.btnPrBG = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    UI.btnPrBG:SetSize(166, 21)
    UI.btnPrBG:SetPoint("LEFT", UI.btnPrRaid, "RIGHT", 6, 0)
    UI.btnPrBG:SetScript("OnClick", function() SendServerCmd(".gscaling set prbg") end)

    -- Quick Promotion Scenarios
    local scHdr = tab6:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    scHdr:SetPoint("TOPLEFT", 4, -132)
    scHdr:SetText("Quick Improvised Encounter Presets")

    local bScDun = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    bScDun:SetSize(166, 21)
    bScDun:SetPoint("TOPLEFT", 4, -148)
    bScDun:SetText("Overworld Dungeon (150yd)")
    bScDun:SetScript("OnClick", function() SendServerCmd(".gscaling promote area 150 trash") end)

    local bScRaid = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    bScRaid:SetSize(166, 21)
    bScRaid:SetPoint("LEFT", bScDun, "RIGHT", 6, 0)
    bScRaid:SetText("Overworld Raid (200yd)")
    bScRaid:SetScript("OnClick", function() SendServerCmd(".gscaling promote area 200 both") end)

    local bScBoss = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    bScBoss:SetSize(166, 21)
    bScBoss:SetPoint("LEFT", bScRaid, "RIGHT", 6, 0)
    bScBoss:SetText("Elites -> Bosses (250yd)")
    bScBoss:SetScript("OnClick", function() SendServerCmd(".gscaling promote area 250 elite") end)

    local areaHeader = tab6:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    areaHeader:SetPoint("TOPLEFT", 4, -178)
    areaHeader:SetText("Custom Promoted Area Creator")

    local radLabel = tab6:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    radLabel:SetPoint("TOPLEFT", 6, -200)
    radLabel:SetText("Radius (yards):")

    UI.radBox = CreateNumericBox(tab6, "GSC_PromoteRadiusBox", 54, 4)
    UI.radBox:SetPoint("LEFT", radLabel, "RIGHT", 8, 0)
    UI.radBox:SetText("150")

    local prModes = {
        { key = "both",  label = "Mode: Both (Trash -> Elite & Elite -> Boss)" },
        { key = "trash", label = "Mode: Trash -> Elite Only" },
        { key = "elite", label = "Mode: Elite -> Boss Only" },
    }
    local prModeIdx = 1

    local btnPrMode = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    btnPrMode:SetSize(338, 22)
    btnPrMode:SetPoint("LEFT", UI.radBox, "RIGHT", 10, 0)
    btnPrMode:SetText(prModes[1].label)
    btnPrMode:SetScript("OnClick", function(self)
        prModeIdx = (prModeIdx % #prModes) + 1
        self:SetText(prModes[prModeIdx].label)
    end)

    local btnPrCreate = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    btnPrCreate:SetSize(250, 22)
    btnPrCreate:SetPoint("TOPLEFT", 4, -228)
    btnPrCreate:SetText("Create Promoted Area Here")
    btnPrCreate:SetScript("OnClick", function()
        local r = ParseInputNumber(UI.radBox, 10, 1000, true) or GS.promote.defRadius or 150
        SendServerCmd(string.format(".gscaling promote area %d %s", r, prModes[prModeIdx].key))
    end)

    local btnPrClear = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    btnPrClear:SetSize(250, 22)
    btnPrClear:SetPoint("LEFT", btnPrCreate, "RIGHT", 8, 0)
    btnPrClear:SetText("Clear All Promotions & Revert")
    btnPrClear:SetScript("OnClick", function() SendServerCmd(".gscaling promote clear") end)

    local zonesHeader = tab6:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    zonesHeader:SetPoint("TOPLEFT", 4, -260)
    zonesHeader:SetText("Active Dynamic Promoted Areas")

    local btnPrChatStatus = CreateFrame("Button", nil, tab6, "UIPanelButtonTemplate")
    btnPrChatStatus:SetSize(112, 18)
    btnPrChatStatus:SetPoint("TOPRIGHT", -4, -258)
    btnPrChatStatus:SetText("Print Status")
    btnPrChatStatus:SetScript("OnClick", function() SendServerCmd(".gscaling promote status") end)

    UI.zoneRows = {}
    for i = 1, 9 do
        local fs = tab6:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 6, -282 - (i - 1) * 18)
        fs:SetPoint("TOPRIGHT", -6, -282 - (i - 1) * 18)
        fs:SetJustifyH("LEFT")
        fs:SetText("")
        UI.zoneRows[i] = fs
    end
end

--- TAB 7: Options ---
do
    local tab7 = tabContents[7]

    local optHeader = tab7:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    optHeader:SetPoint("TOPLEFT", 4, -2)
    optHeader:SetText("Display & Addon Options")

    local function CreateOptCB(yOff, label, dbKey, onToggle)
        local cb = CreateFrame("CheckButton", nil, tab7, "UICheckButtonTemplate")
        cb:SetSize(22, 22)
        cb:SetPoint("TOPLEFT", 2, yOff)
        local txt = cb:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        txt:SetPoint("LEFT", cb, "RIGHT", 4, 0)
        txt:SetText(label)
        cb.dbKey = dbKey
        cb:SetScript("OnClick", function(self)
            local val = self:GetChecked() and true or false
            if GlobalScalingUIDB then GlobalScalingUIDB[dbKey] = val end
            if onToggle then onToggle(val) end
            if UI.blizzPanel and UI.blizzPanel:IsShown() and RefreshBlizzOptionsPanel then RefreshBlizzOptionsPanel() end
        end)
        return cb
    end

    UI.optCBs = {
        CreateOptCB(-24,  "Show Floating Status HUD", "showHUD", function() RefreshStatusHUD() end),
        CreateOptCB(-48,  "Lock Floating Status HUD position", "lockHUD"),
        CreateOptCB(-72,  "Auto-inspect targeted creatures in real time", "autoTargetSync"),
        CreateOptCB(-96,  "Show scaling details on creature tooltips", "showUnitTooltip"),
        CreateOptCB(-120, "Show Zone Scaling Banner upon entering dungeons or raids", "showEnvBanner"),
        CreateOptCB(-144, "Show Scaled Max-Level Quest Gold notification toasts", "showQuestToasts"),
        CreateOptCB(-168, "Play subtle sound on notifications", "playSounds"),
        CreateOptCB(-192, "Show Minimap button", "showMinimap", function(val)
            if GSC_MinimapButton then
                if val then GSC_MinimapButton:Show() else GSC_MinimapButton:Hide() end
            end
        end),
    }

    UI.btnDemo = CreateFrame("Button", nil, tab7, "UIPanelButtonTemplate")
    UI.btnDemo:SetSize(250, 24)
    UI.btnDemo:SetPoint("TOPLEFT", 4, -230)
    UI.btnDemo:SetText("Preview Floating HUD & Gold Toast")
    UI.btnDemo:SetScript("OnClick", function()
        GS.demoMode = not GS.demoMode
        RefreshStatusHUD()
        if GS.demoMode then ShowQuestGoldToast(9999, 132300) end
    end)

    UI.btnResetPos = CreateFrame("Button", nil, tab7, "UIPanelButtonTemplate")
    UI.btnResetPos:SetSize(250, 24)
    UI.btnResetPos:SetPoint("LEFT", UI.btnDemo, "RIGHT", 8, 0)
    UI.btnResetPos:SetText("Reset All Window Positions")
    UI.btnResetPos:SetScript("OnClick", function()
        statusHUD:ClearAllPoints()
        statusHUD:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -220, -285)
        panel:ClearAllPoints()
        panel:SetPoint("CENTER", UIParent, "CENTER", 0, 0)
        if GlobalScalingUIDB then
            GlobalScalingUIDB.hudPoint   = { "TOPRIGHT", "UIParent", "TOPRIGHT", -220, -285 }
            GlobalScalingUIDB.panelPoint = { "CENTER",   "UIParent", "CENTER",   0,    0    }
        end
        PrintMsg("Window positions reset.")
    end)

    local optCmdHint = tab7:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    optCmdHint:SetPoint("TOPLEFT", 4, -270)
    optCmdHint:SetWidth(506)
    optCmdHint:SetJustifyH("LEFT")
    optCmdHint:SetText("Slash commands: /gscale (or /gscaling) | config | tuning | sizes | target | promote | options | hud | update | sync | demo | minimap\n(Uses /gscale to avoid any conflict with GearScore /gs.)")
end

RefreshPanelUI = function()
    if GS.synced then
        UI.panelSyncLabel:SetText("|cff40ff80Synced|r" .. (GS.isAdmin and " |cffffd700(Admin)|r" or ""))
    else
        UI.panelSyncLabel:SetText("|cffffaa00Waiting sync...|r")
    end

    local s  = GS.state
    local e  = GS.env
    local f  = GS.follow
    local p  = GS.promote
    local sz = GS.sizes

    -- Tab 1: Overview
    local zone = GetRealZoneText() or ("Map #" .. tostring(e.mapId))
    local diffStr = GetDiffLabel(e.envType, e.diff)
    UI.ovStatusLine:SetText(string.format("Module: %s  |  Dungeons: %s  |  Raids: %s  |  Battlegrounds: %s",
        s.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r",
        s.affDun and "ON" or "OFF", s.affRaid and "ON" or "OFF", s.affBG and "ON" or "OFF"))
    UI.ovZoneLine:SetText(string.format("Zone: |cffffffff%s|r (%s%s)  ->  Base Level |cffffd700%d|r (%s)",
        zone, ENV_LABELS[e.envType] or "World", diffStr ~= "" and (" " .. diffStr) or "",
        e.effBaseLvl, e.isExcluded and "|cffff5555Excluded Map|r" or e.lvlSource))
    UI.ovLevelsLine:SetText(string.format("Fixed Base Levels  ->  Overworld: |cffffd700%d|r  |  Dungeon: |cffffd700%d|r  |  Raid: |cffffd700%d|r",
        s.owLvl, s.dunLvl, s.raidLvl))
    UI.ovMultsLine:SetText(string.format("Multipliers  ->  General: |cff66eeff%.2fx|r  |  Overworld: |cff66eeff%.2fx|r  |  Health: %.2fx  |  Damage: %.2fx  |  Spell: %.2fx",
        s.multGen, s.multOW, s.multHP or 1.0, s.multDmg or 1.0, s.multSpell or 1.0))
    UI.ovRewardsLine:SetText(string.format("Quest XP: %s (%.2fx, Max-Level Gold: %s)  |  Corpse Loot Gold: %s (Max %.0fx)",
        s.qXpOn and "|cff40ff80ON|r" or "|cff888888OFF|r", s.qXpMult, s.qXpMaxGold and "ON" or "OFF",
        s.goldOn and "|cff40ff80ON|r" or "|cff888888OFF|r", s.goldMaxR))
    UI.ovVisualLine:SetText(string.format("Portraits: %s  |  Overworld Sizes: %s  |  Instance Sizes: %s  |  Friendly Sizes: %s",
        s.visRank and "ON" or "OFF", e.sizeOW and "ON" or "OFF", e.sizeMap and "ON" or "OFF", e.sizeFriendly and "ON" or "OFF"))

    local fpActiveStr = (f.fpLvl > 0 and f.fpName ~= "")
        and string.format("|cff40ff80%s (Level %d)|r%s", f.fpName, f.fpLvl, f.fpManual and " [Manual]" or "")
        or (f.fpOn and (f.fpFallback and "|cffffaa00Offline (Fixed Level)|r" or "|cffff6666Offline (Paused)|r") or "|cff888888OFF|r")
    UI.flNamedLine:SetText("Tracked Player: " .. fpActiveStr)
    UI.flScopeLine:SetText(string.format("Scope: Overworld %s | Dungeons %s | Raids %s | Only Around Player: %s (%d yd)",
        f.fpOW and "ON" or "OFF", f.fpDun and "ON" or "OFF", f.fpRaid and "ON" or "OFF",
        f.fpOnlyAround and "YES" or "NO", f.fpRadius))

    local ilExtra = (e.instLeaderName ~= "" and e.instLeaderLvl > 0)
        and string.format("  (Current: %s Level %d)", e.instLeaderName, e.instLeaderLvl) or ""
    UI.flLeaderLine:SetText(string.format("Instance Leader: %s  |  Dungeons %s  |  Raids %s  |  Priority: %s%s",
        f.ilOn and "|cff40ff80ON|r" or "|cff888888OFF|r",
        f.ilDun and "ON" or "OFF", f.ilRaid and "ON" or "OFF", f.ilPrio and "Leader" or "Named Player", ilExtra))

    FormatToggleBtn(UI.btnFollowLeader, "Instance Leader",  f.ilOn)
    FormatToggleBtn(UI.btnFpOW,         "Overworld",        f.fpOW)
    FormatToggleBtn(UI.btnFpDun,        "Dungeons",         f.fpDun)
    FormatToggleBtn(UI.btnFpRaid,       "Raids",            f.fpRaid)
    FormatToggleBtn(UI.btnFpOnlyAround, "Only Around",      f.fpOnlyAround)
    UI.btnFpFallback:SetText(f.fpFallback and "Offline: |cff40ff80Fixed Level|r" or "Offline: |cffff8844Pause|r")
    UI.btnIlPrio:SetText(f.ilPrio and "Priority: |cff66eeffLeader First|r" or "Priority: |cffffd700Named First|r")
    SyncEditBoxText(UI.fpRadBox, tostring(f.fpRadius or 200))
    FormatToggleBtn(UI.btnToggleMod1, "Module", s.enable)
    if UI.btnExclMap1 then UI.btnExclMap1:SetText(e.isExcluded and "|cff40ff80Unexclude This Map|r" or "Exclude This Map") end

    -- Tab 2: Scaling
    SyncEditBoxText(UI.cfgOwLvlBox,     tostring(s.owLvl or 80))
    SyncEditBoxText(UI.cfgDunLvlBox,    tostring(s.dunLvl or 80))
    SyncEditBoxText(UI.cfgRaidLvlBox,   tostring(s.raidLvl or 80))
    SyncEditBoxText(UI.cfgMultGenBox,   string.format("%.2f", s.multGen or 1.0))
    SyncEditBoxText(UI.cfgMultOWBox,    string.format("%.2f", s.multOW or 1.0))
    SyncEditBoxText(UI.cfgMultHPBox,    string.format("%.2f", s.multHP or 1.0))
    SyncEditBoxText(UI.cfgMultDmgBox,   string.format("%.2f", s.multDmg or 1.0))
    SyncEditBoxText(UI.cfgMultSpellBox, string.format("%.2f", s.multSpell or 1.0))
    SyncEditBoxText(UI.cfgElemMBox,     string.format("%.2f", s.elemMelee or 0.38))
    SyncEditBoxText(UI.cfgElemWBox,     string.format("%.2f", s.elemWeapon or 0.38))
    SyncEditBoxText(UI.cfgQxpMultBox,   string.format("%.2f", s.qXpMult or 1.0))
    SyncEditBoxText(UI.cfgQGoldMultBox, string.format("%.2f", s.qXpGoldMult or 1.0))
    SyncEditBoxText(UI.cfgGoldMaxRBox,  string.format("%.1f", s.goldMaxR or 20.0))

    FormatToggleBtn(UI.btnCfgDun,     "Dungeons",      s.affDun)
    FormatToggleBtn(UI.btnCfgRaid,    "Raids",         s.affRaid)
    FormatToggleBtn(UI.btnCfgBG,      "Battlegrounds", s.affBG)
    FormatToggleBtn(UI.btnCfgVisRank, "Portraits",     s.visRank)
    FormatToggleBtn(UI.btnCfgQXP,     "Quest XP Scaling",    s.qXpOn)
    FormatToggleBtn(UI.btnCfgQMaxG,   "Max-Level Gold",      s.qXpMaxGold)
    FormatToggleBtn(UI.btnCfgQVis,    "Quest Log Visual",    s.qXpVis)
    FormatToggleBtn(UI.btnCfgGold,    "Corpse Loot Gold",    s.goldOn)

    -- Tab 3: Tuning
    local isInstMode = (GS.tuneRankMode == 1)
    if UI.btnTuneRankMode then
        UI.btnTuneRankMode:SetText(isInstMode and "Editing: |cff66eeffCurrent Instance Ranks|r" or "Editing: |cffffd700Overworld Ranks|r")
    end
    if UI.rankStatusLbl then
        if isInstMode then
            if GS.instRanks.hasInst then
                UI.rankStatusLbl:SetText(string.format("|cff66eeffActive Instance:|r %s (Map %d, Diff %d)", zone, e.mapId, e.diff))
            else
                UI.rankStatusLbl:SetText("|cffffaa33Not inside a Dungeon or Raid. Enter an instance to edit Instance Rank multipliers.|r")
            end
        else
            UI.rankStatusLbl:SetText("|cffffd700Editing Global Overworld Rank Multipliers (Normal, Elite, Rare Elite, Skull Boss).|r")
        end
    end
    local owLabels   = { [0] = "Normal (0)", [1] = "Elite (1)", [2] = "Rare Elite (2)", [3] = "Skull Boss (3)" }
    local instLabels = { [0] = "Trash (0)",  [1] = "Commander (1)", [2] = "Mini-Boss (2)", [3] = "Skull Boss (3)" }
    local srcRanks = isInstMode and GS.instRanks or GS.owRanks
    for rIdx = 0, 3 do
        if UI.rankRowLbls[rIdx] then UI.rankRowLbls[rIdx]:SetText(isInstMode and instLabels[rIdx] or owLabels[rIdx]) end
        local rd = srcRanks[rIdx] or { hp = 1.0, dmg = 1.0, spell = 1.0 }
        SyncEditBoxText(UI.rankBoxes[rIdx].hp,    string.format("%.2f", rd.hp or 1.0))
        SyncEditBoxText(UI.rankBoxes[rIdx].dmg,   string.format("%.2f", rd.dmg or 1.0))
        SyncEditBoxText(UI.rankBoxes[rIdx].spell, string.format("%.2f", rd.spell or 1.0))
    end
    for eIdx = 0, 2 do
        local ex = GS.expansions[eIdx]
        SyncEditBoxText(UI.expBoxes[eIdx].hp,    string.format("%.2f", ex.hp or 1.0))
        SyncEditBoxText(UI.expBoxes[eIdx].dmg,   string.format("%.2f", ex.dmg or 1.0))
        SyncEditBoxText(UI.expBoxes[eIdx].spell, string.format("%.2f", ex.spell or 1.0))
        SyncEditBoxText(UI.expBoxes[eIdx].spExp, string.format("%.2f", ex.spExp or 1.0))
    end

    -- Tab 4: Sizes
    FormatToggleBtn(UI.btnCfgSizeOW,  "Overworld Sizes",     e.sizeOW)
    FormatToggleBtn(UI.btnCfgSizeMap, "Instance Map Sizes",  e.sizeMap)
    FormatToggleBtn(UI.btnCfgSizeFr,  "Resize Friendly NPCs",e.sizeFriendly)
    SyncEditBoxText(UI.owSizeBoxes.owTrash,     string.format("%.2f", sz.owTrash or 1.0))
    SyncEditBoxText(UI.owSizeBoxes.owElite,     string.format("%.2f", sz.owElite or 1.0))
    SyncEditBoxText(UI.owSizeBoxes.owRareElite, string.format("%.2f", sz.owRareElite or 1.0))
    SyncEditBoxText(UI.owSizeBoxes.owRare,      string.format("%.2f", sz.owRare or 1.0))
    SyncEditBoxText(UI.owSizeBoxes.owBoss,      string.format("%.2f", sz.owBoss or 1.0))
    SyncEditBoxText(UI.mpTrashBox,              string.format("%.2f", sz.mapTrash or 1.0))
    SyncEditBoxText(UI.mpBossBox,               string.format("%.2f", sz.mapBoss or 1.0))
    if UI.mpSizeHdr then
        UI.mpSizeHdr:SetText(string.format("Current Map Sizes — %s (Map ID: %d)", zone, e.mapId or 0))
    end

    local t = GS.target
    if UI.tgtSizeHdr then
        if t.valid then
            UI.tgtSizeHdr:SetText(string.format("Selected Creature: |cffffffff%s|r (Entry %d | Live Scale: %.2fx%s)",
                t.name, t.entry, t.scale, t.hasSizeOv and string.format(" | Override: %.2fx", t.customSize) or ""))
        else
            UI.tgtSizeHdr:SetText("Selected Creature Size Override (Select any creature to customize)")
        end
    end
    SyncEditBoxText(UI.tgtSizeBox, string.format("%.2f", (t.valid and t.hasSizeOv) and t.customSize or 1.50))

    -- Tab 5: Target Inspector
    if not t.valid then
        UI.tgtLines[1]:SetText("|cffaaaaaaNo creature currently inspected.|r")
        UI.tgtLines[2]:SetText("|cff888888Target any creature (auto-inspect) or click 'Inspect Target'.|r")
        for i = 3, 9 do UI.tgtLines[i]:SetText("") end
        FormatToggleBtn(UI.btnTgtExcl,      "Exclude Creature", false)
        FormatToggleBtn(UI.btnTgtForceBoss, "Force Boss",       false)
    else
        local flags = {}
        if t.isCustom then table.insert(flags, "|cffffd700[CUSTOM]|r") end
        if t.isElemMelee then table.insert(flags, "|cff66ccff[ELEMENTAL MELEE]|r") end
        if t.isExcluded then table.insert(flags, "|cffff4444[EXCLUDED]|r") end
        local flagStr = (#flags > 0) and (" " .. table.concat(flags, " ")) or ""
        UI.tgtLines[1]:SetText(string.format("|cffffffff%s|r%s  |  Entry: %d (Diff: %d)  |  %s",
            t.name, flagStr, t.entry, t.diffEntry, ENV_LABELS[t.envType] or "World"))
        UI.tgtLines[2]:SetText(string.format("Level: Native |cffaaaaaa%d|r -> Live |cffffd700%d|r (Rank Bonus: %+d)  |  Scale: |cff66eeff%.2fx|r",
            t.nativeLvl, t.liveLvl, t.lvlBonus, t.scale))
        UI.tgtLines[3]:SetText(string.format("Rank: %s  ->  |cff40ff80%s|r  [%s]",
            GetRankLabel(t.nativeRank, t.envType), GetRankLabel(t.effRank, t.envType), t.rankSource))
        UI.tgtLines[4]:SetText(string.format("Active Multipliers: Health %.2fx | Damage %.2fx | Spell %.2fx | DoT %.2fx | Armor %.2fx",
            t.hpMult, t.dmgMult, t.spellMult, t.dotMult, t.armorMult))
        UI.tgtLines[5]:SetText(string.format("Intrinsic Ratios: Health %.2fx | Damage %.2fx | Spell %.2fx | DoT %.2fx",
            t.intHp, t.intDmg, t.intSpell, t.intDoT))
        UI.tgtLines[6]:SetText(string.format("Intrinsic (cont.): Heal %.2fx | Core-Scaled Spells %.2fx",
            t.intHeal, t.intCoreSp))
        UI.tgtLines[7]:SetText(string.format("Corpse Loot Gold Multiplier: |cffffd700%.2fx|r (Config Rank Gold: %.2fx)",
            t.effGoldMult, t.cfgGoldMult))
        UI.tgtLines[8]:SetText(string.format("Live Stats: Health |cff40ff80%s|r  |  Armor %s  |  Attack Power %s",
            FormatNumber(t.maxHp), FormatNumber(t.armor), FormatNumber(t.ap)))
        UI.tgtLines[9]:SetText(string.format("Per-Entry Overrides: Force Boss %s | Size Override %s | CustomCreature %s",
            t.isForceBoss and "|cff40ff80YES|r" or "NO",
            t.hasSizeOv and string.format("|cff66eeff%.2fx|r", t.customSize) or "NO",
            t.isCustom and ("|cffffd700Lv " .. tostring(t.customBaseLv) .. "|r") or "NO"))

        FormatToggleBtn(UI.btnTgtExcl,      "Exclude Creature", t.isExcluded)
        FormatToggleBtn(UI.btnTgtForceBoss, "Force Boss",       t.isForceBoss)
    end

    -- Tab 6: Promote
    UI.prLine1:SetText(string.format("Global Overworld: %s  |  Trash -> Elite: %s  |  Elite -> Boss: %s",
        p.dynOn and "|cff40ff80ON|r" or "|cff888888OFF|r",
        p.trash and "|cffffd700ON|r" or "OFF",
        p.elite and "|cffff7744ON|r" or "OFF"))
    UI.prLine2:SetText(string.format("City NPCs: %s  |  Dungeons: %s  |  Raids: %s  |  Battlegrounds: %s",
        p.city and "YES" or "NO", p.dun and "YES" or "NO", p.raid and "YES" or "NO", p.bg and "YES" or "NO"))
    UI.prLine3:SetText(string.format("Active Dynamic Areas: |cffffd700%d|r  |  Default Radius: %d yards",
        p.zoneCount, p.defRadius))

    FormatToggleBtn(UI.btnPrTrash, "Trash -> Elite",  p.trash)
    FormatToggleBtn(UI.btnPrElite, "Elite -> Boss",   p.elite)
    FormatToggleBtn(UI.btnPrCity,  "City NPCs",       p.city)
    FormatToggleBtn(UI.btnPrDun,   "In Dungeons",     p.dun)
    FormatToggleBtn(UI.btnPrRaid,  "In Raids",        p.raid)
    FormatToggleBtn(UI.btnPrBG,    "In Battlegrounds",p.bg)

    if #p.zones == 0 then
        UI.zoneRows[1]:SetText("|cff888888No active promoted areas. Use a Quick Preset or 'Create Promoted Area Here' above.|r")
        for i = 2, 9 do UI.zoneRows[i]:SetText("") end
    else
        for i = 1, 9 do
            local z = p.zones[i]
            if z then
                local mStr = (z.trash and z.elite) and "Trash + Elite" or (z.trash and "Trash -> Elite" or "Elite -> Boss")
                local hereTag = (z.mapId == e.mapId) and " |cff40ff80[This Map]|r" or ""
                UI.zoneRows[i]:SetText(string.format("#%d  Map %d at (%.0f, %.0f)  Radius %d yd  |cffffd700[%s]|r%s",
                    z.idx, z.mapId, z.x, z.y, z.radius, mStr, hereTag))
            else
                UI.zoneRows[i]:SetText("")
            end
        end
    end

    -- Tab 7: Options
    if GlobalScalingUIDB then
        for _, cb in ipairs(UI.optCBs) do
            cb:SetChecked(GlobalScalingUIDB[cb.dbKey] and true or false)
        end
    end
end

--------------------------------------------------------------------------------
-- 4. Draggable Minimap Button + Right-Click Quick Action Menu
--------------------------------------------------------------------------------

local quickDropdown = CreateFrame("Frame", "GSC_QuickDropDown", UIParent, "UIDropDownMenuTemplate")

local function InitQuickDropdown(self, level)
    local info = UIDropDownMenu_CreateInfo()
    info.isTitle = true
    info.notCheckable = true
    info.text = "|cff33ff99Global Scaling Quick Menu|r"
    UIDropDownMenu_AddButton(info, level)

    local items = {
        {
            text = (GlobalScalingUIDB and GlobalScalingUIDB.showHUD) and "Hide Status HUD" or "Show Status HUD",
            func = function() GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD; RefreshStatusHUD() end,
        },
        { text = "Open Scaling & Multipliers",           func = function() SelectTab(2); panel:Show() end },
        { text = "Open Rank & Expansion Tuning",         func = function() SelectTab(3); panel:Show() end },
        { text = "|cff66eeffOpen Visual Sizes Studio|r", func = function() SelectTab(4); panel:Show() end },
        { text = "Preset: Solo Leveling (Follow Me)",    func = function() SendServerCmd(".gscaling preset solo_leveling") end },
        { text = "Preset: Group / Bots Level 80",        func = function() SendServerCmd(".gscaling preset group80") end },
        { text = "Update Nearby Creatures",              func = function() SendServerCmd(".gscaling update") end },
        { text = "|cffffaa33Promote Area Here (150yd)|r",func = function() SendServerCmd(".gscaling promote area 150 both") end },
        { text = "Clear All Promotions",                 func = function() SendServerCmd(".gscaling promote clear") end },
        {
            text = GS.state.enable and "|cffff6666Disable Global Scaling|r" or "|cff40ff80Enable Global Scaling|r",
            func = function() SendServerCmd(".gscaling toggle") end,
        },
    }

    for _, def in ipairs(items) do
        local btn = UIDropDownMenu_CreateInfo()
        btn.notCheckable = true
        btn.text = def.text
        btn.func = def.func
        UIDropDownMenu_AddButton(btn, level)
    end
end

UIDropDownMenu_Initialize(quickDropdown, InitQuickDropdown, "MENU")

local minimapBtn = CreateFrame("Button", "GSC_MinimapButton", Minimap)
minimapBtn:SetSize(31, 31)
minimapBtn:SetFrameStrata("MEDIUM")
minimapBtn:SetFrameLevel(8)
minimapBtn:RegisterForClicks("LeftButtonUp", "RightButtonUp")
minimapBtn:RegisterForDrag("LeftButton")
minimapBtn:SetHighlightTexture("Interface\\Minimap\\UI-Minimap-ZoomButton-Highlight")

do
    local mmBg = minimapBtn:CreateTexture(nil, "BACKGROUND")
    mmBg:SetTexture("Interface\\Icons\\INV_Misc_Map_01")
    mmBg:SetSize(20, 20)
    mmBg:SetPoint("CENTER", 0, 1)

    local mmBorder = minimapBtn:CreateTexture(nil, "OVERLAY")
    mmBorder:SetTexture("Interface\\Minimap\\MiniMap-TrackingBorder")
    mmBorder:SetSize(52, 52)
    mmBorder:SetPoint("TOPLEFT", 0, 0)
end

UpdateMinimapPosition = function()
    local angle = math.rad((GlobalScalingUIDB and GlobalScalingUIDB.minimapAngle) or 195)
    local x = math.cos(angle) * 80
    local y = math.sin(angle) * 80
    minimapBtn:ClearAllPoints()
    minimapBtn:SetPoint("CENTER", Minimap, "CENTER", x, y)
end

minimapBtn:SetScript("OnDragStart", function(self)
    self:SetScript("OnUpdate", function()
        local mx, my = Minimap:GetCenter()
        local cx, cy = GetCursorPosition()
        local scale  = Minimap:GetEffectiveScale()
        cx, cy = cx / scale, cy / scale
        local angle = math.deg(math.atan2(cy - my, cx - mx))
        if GlobalScalingUIDB then GlobalScalingUIDB.minimapAngle = angle end
        UpdateMinimapPosition()
    end)
end)
minimapBtn:SetScript("OnDragStop", function(self) self:SetScript("OnUpdate", nil) end)

minimapBtn:SetScript("OnClick", function(self, button)
    if button == "RightButton" then ToggleDropDownMenu(1, nil, quickDropdown, self, 0, 0)
    else
        if panel:IsShown() then panel:Hide() else RefreshPanelUI(); SelectTab(activeTab); panel:Show() end
    end
end)

minimapBtn:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_LEFT")
    GameTooltip:AddLine("|cff33ff99Global Scaling|r  |cff888888v2.3.0|r")
    GameTooltip:AddLine("Status: " .. (GS.state.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r"), 1, 1, 1)
    GameTooltip:AddLine(string.format("Zone Base Level: |cffffd700%d|r (%s)  |  General %.2fx",
        GS.env.effBaseLvl, GS.env.lvlSource, GS.state.multGen), 0.85, 0.95, 1.0)
    GameTooltip:AddLine(string.format("Stat Mults: HP %.2fx | Damage %.2fx | Spell %.2fx",
        GS.state.multHP or 1.0, GS.state.multDmg or 1.0, GS.state.multSpell or 1.0), 0.8, 0.9, 0.85)
    if GS.promote.dynOn or GS.promote.zoneCount > 0 then
        GameTooltip:AddLine(string.format("Promotion: |cffffaa33Active (%d area(s))|r", GS.promote.zoneCount), 1, 0.8, 0.3)
    end
    GameTooltip:AddLine(" ")
    GameTooltip:AddLine("|cff00ff00Left-Click:|r Open Control Panel", 0.8, 0.8, 0.8)
    GameTooltip:AddLine("|cff00ff00Right-Click:|r Quick Scaling, Presets & Sizes Menu", 0.8, 0.8, 0.8)
    GameTooltip:Show()
end)
minimapBtn:SetScript("OnLeave", function() GameTooltip:Hide() end)

--------------------------------------------------------------------------------
-- 5. Subtle Creature Tooltip Integration
--------------------------------------------------------------------------------

GameTooltip:HookScript("OnTooltipCleared", function(self) self._gscStamped = nil end)

GameTooltip:HookScript("OnTooltipSetUnit", function(self)
    if self._gscStamped or not GlobalScalingUIDB or not GlobalScalingUIDB.showUnitTooltip or not GS.synced then return end
    local _, unit = self:GetUnit()
    if not unit or UnitIsPlayer(unit) then return end

    local t = GS.target
    if t.valid and UnitExists("target") and UnitIsUnit(unit, "target") then
        self._gscStamped = true
        if t.isExcluded then
            self:AddLine("|cff33ff99[Global Scaling]|r Excluded creature", 0.9, 0.4, 0.4)
        else
            self:AddLine(string.format("|cff33ff99[Global Scaling]|r Native Level %d -> %d | %s [%s]",
                t.nativeLvl, t.liveLvl, GetRankLabel(t.effRank, t.envType), t.rankSource), 0.55, 1.0, 0.75)
            self:AddLine(string.format("  Health %.1fx | Damage %.1fx | Spell %.1fx | Gold %.1fx | Scale %.2fx",
                t.hpMult * t.intHp, t.dmgMult * t.intDmg, t.spellMult * t.intSpell, t.effGoldMult, t.scale), 0.80, 0.92, 0.85)
        end
        self:Show()
        return
    end

    if not UnitCanAttack("player", unit) then return end
    local e = GS.env
    if GS.state.enable and e.isActiveHere and not e.isExcluded then
        self._gscStamped = true
        local line = string.format("|cff33ff99[Global Scaling]|r Scaled Zone: Base Level %d (%s)", e.effBaseLvl, e.lvlSource)
        if GS.promote.dynOn or GS.promote.zoneCount > 0 then
            line = line .. " |cffffaa33[Promote Active]|r"
        end
        self:AddLine(line, 0.65, 0.95, 0.78)
        self:Show()
    end
end)

--------------------------------------------------------------------------------
-- 6. Protocol Parser (CHAT_MSG_ADDON prefix "GSC") & Event Loop
--------------------------------------------------------------------------------

local function RefreshAllViews()
    RefreshStatusHUD()
    if panel:IsShown() then RefreshPanelUI() end
    if UI.blizzPanel and UI.blizzPanel:IsShown() and RefreshBlizzOptionsPanel then RefreshBlizzOptionsPanel() end
end

local function HandleAddonMessage(msg)
    if not msg or msg == "" then return end
    local p = { strsplit("|", msg) }
    local tag = p[1]

    if tag == "STATE" then
        GS.synced            = true
        GS.state.enable      = (tonumber(p[2]) == 1)
        GS.state.affDun      = (tonumber(p[3]) == 1)
        GS.state.affRaid     = (tonumber(p[4]) == 1)
        GS.state.affBG       = (tonumber(p[5]) == 1)
        GS.state.owLvl       = tonumber(p[6]) or 80
        GS.state.dunLvl      = tonumber(p[7]) or 80
        GS.state.raidLvl     = tonumber(p[8]) or 80
        GS.state.multGen     = tonumber(p[9]) or 1.0
        GS.state.multOW      = tonumber(p[10]) or 1.0
        GS.state.elemMelee   = tonumber(p[11]) or 0.38
        GS.state.elemWeapon  = tonumber(p[12]) or 0.38
        GS.state.qXpOn       = (tonumber(p[13]) == 1)
        GS.state.qXpMult     = tonumber(p[14]) or 1.0
        GS.state.qXpMaxGold  = (tonumber(p[15]) == 1)
        GS.state.qXpGoldMult = tonumber(p[16]) or 1.0
        GS.state.qXpVis      = (tonumber(p[17]) == 1)
        GS.state.goldOn      = (tonumber(p[18]) == 1)
        GS.state.goldMaxR    = tonumber(p[19]) or 20.0
        GS.state.visRank     = (tonumber(p[20]) == 1)
        GS.isAdmin           = (tonumber(p[21]) == 1)
        RefreshAllViews()

    elseif tag == "STATEX" then
        GS.state.multHP      = tonumber(p[2]) or 1.0
        GS.state.multDmg     = tonumber(p[3]) or 1.0
        GS.state.multSpell   = tonumber(p[4]) or 1.0
        GS.expansions[0].hp    = tonumber(p[5])  or 1.0
        GS.expansions[0].dmg   = tonumber(p[6])  or 1.0
        GS.expansions[0].spell = tonumber(p[7])  or 1.0
        GS.expansions[1].hp    = tonumber(p[8])  or 1.0
        GS.expansions[1].dmg   = tonumber(p[9])  or 1.0
        GS.expansions[1].spell = tonumber(p[10]) or 1.0
        GS.expansions[2].hp    = tonumber(p[11]) or 1.0
        GS.expansions[2].dmg   = tonumber(p[12]) or 1.0
        GS.expansions[2].spell = tonumber(p[13]) or 1.0
        GS.expansions[0].spExp = tonumber(p[14]) or 1.20
        GS.expansions[1].spExp = tonumber(p[15]) or 1.00
        GS.expansions[2].spExp = tonumber(p[16]) or 1.00
        RefreshAllViews()

    elseif tag == "SIZES" then
        GS.sizes.owContId    = tonumber(p[2]) or 0
        GS.sizes.owTrash     = tonumber(p[3]) or 1.0
        GS.sizes.owElite     = tonumber(p[4]) or 1.0
        GS.sizes.owRareElite = tonumber(p[5]) or 1.0
        GS.sizes.owRare      = tonumber(p[6]) or 1.0
        GS.sizes.owBoss      = tonumber(p[7]) or 1.0
        GS.sizes.mapTrash    = tonumber(p[8]) or 1.0
        GS.sizes.mapBoss     = tonumber(p[9]) or 1.0
        RefreshAllViews()

    elseif tag == "OWRANKS" then
        for i = 0, 3 do
            local base = 2 + i * 3
            GS.owRanks[i] = {
                hp    = tonumber(p[base])     or 1.0,
                dmg   = tonumber(p[base + 1]) or 1.0,
                spell = tonumber(p[base + 2]) or 1.0,
            }
        end
        RefreshAllViews()

    elseif tag == "INSTRANKS" then
        GS.instRanks.hasInst = (tonumber(p[2]) == 1)
        for i = 0, 3 do
            local base = 3 + i * 3
            GS.instRanks[i] = {
                hp    = tonumber(p[base])     or 1.0,
                dmg   = tonumber(p[base + 1]) or 1.0,
                spell = tonumber(p[base + 2]) or 1.0,
            }
        end
        RefreshAllViews()

    elseif tag == "FOLLOW" then
        GS.synced              = true
        GS.follow.fpOn         = (tonumber(p[2]) == 1)
        GS.follow.fpOW         = (tonumber(p[3]) == 1)
        GS.follow.fpDun        = (tonumber(p[4]) == 1)
        GS.follow.fpRaid       = (tonumber(p[5]) == 1)
        GS.follow.fpOnlyAround = (tonumber(p[6]) == 1)
        GS.follow.fpRadius     = tonumber(p[7]) or 200
        GS.follow.fpFallback   = (tonumber(p[8]) == 1)
        GS.follow.fpManual     = (tonumber(p[9]) == 1)
        GS.follow.fpLvl        = tonumber(p[10]) or 0
        GS.follow.fpName       = p[11] or ""
        GS.follow.ilOn         = (tonumber(p[12]) == 1)
        GS.follow.ilDun        = (tonumber(p[13]) == 1)
        GS.follow.ilRaid       = (tonumber(p[14]) == 1)
        GS.follow.ilPrio       = (tonumber(p[15]) == 1)
        RefreshAllViews()

    elseif tag == "PROMOTE" then
        GS.synced            = true
        GS.promote.dynOn     = (tonumber(p[2]) == 1)
        GS.promote.trash     = (tonumber(p[3]) == 1)
        GS.promote.elite     = (tonumber(p[4]) == 1)
        GS.promote.city      = (tonumber(p[5]) == 1)
        GS.promote.dun       = (tonumber(p[6]) == 1)
        GS.promote.raid      = (tonumber(p[7]) == 1)
        GS.promote.bg        = (tonumber(p[8]) == 1)
        GS.promote.defRadius = tonumber(p[9]) or 150
        GS.promote.zoneCount = tonumber(p[10]) or 0
        RefreshAllViews()

    elseif tag == "ZONES" and p[2] == "CLEAR" then
        GS.promote.zones = {}
        RefreshAllViews()

    elseif tag == "ZONE" then
        table.insert(GS.promote.zones, {
            idx    = tonumber(p[2]) or (#GS.promote.zones + 1),
            mapId  = tonumber(p[3]) or 0,
            x      = tonumber(p[4]) or 0,
            y      = tonumber(p[5]) or 0,
            radius = tonumber(p[6]) or 150,
            trash  = (tonumber(p[7]) == 1),
            elite  = (tonumber(p[8]) == 1),
        })
        RefreshAllViews()

    elseif tag == "ENV" then
        GS.synced              = true
        local newMapId         = tonumber(p[2]) or 0
        GS.env.mapId           = newMapId
        GS.env.diff            = tonumber(p[3]) or 0
        GS.env.envType         = tonumber(p[4]) or 0
        GS.env.isExcluded      = (tonumber(p[5]) == 1)
        GS.env.isActiveHere    = (tonumber(p[6]) == 1)
        GS.env.effBaseLvl      = tonumber(p[7]) or 80
        GS.env.lvlSource       = p[8] or "Fixed"
        GS.env.instLeaderName  = p[9] or ""
        GS.env.instLeaderLvl   = tonumber(p[10]) or 0
        GS.env.sizeOW          = (tonumber(p[11]) == 1)
        GS.env.sizeMap         = (tonumber(p[12]) == 1)
        GS.env.sizeFriendly    = (tonumber(p[13]) == 1)

        if newMapId ~= GS.lastBannerMapId then
            GS.lastBannerMapId = newMapId
            if GS.env.envType == 1 or GS.env.envType == 2 then ShowEnvBanner() end
        end
        RefreshAllViews()

    elseif tag == "TARGET" and p[2] == "NONE" then
        GS.target.valid = false
        RefreshAllViews()

    elseif tag == "TGT1" then
        GS.target.valid       = true
        GS.target.guidRaw     = p[2] or ""
        GS.target.entry       = tonumber(p[3]) or 0
        GS.target.diffEntry   = tonumber(p[4]) or 0
        GS.target.envType     = tonumber(p[5]) or 0
        GS.target.isCustom    = (tonumber(p[6]) == 1)
        GS.target.isElemMelee = (tonumber(p[7]) == 1)
        GS.target.isExcluded  = (tonumber(p[8]) == 1)
        GS.target.nativeRank  = tonumber(p[9]) or 0
        GS.target.effRank     = tonumber(p[10]) or 0
        GS.target.nativeLvl   = tonumber(p[11]) or 0
        GS.target.liveLvl     = tonumber(p[12]) or 0
        GS.target.lvlBonus    = tonumber(p[13]) or 0
        GS.target.rankSource  = p[14] or "Native"
        GS.target.name        = p[15] or "Unknown"
        RefreshAllViews()

    elseif tag == "TGT2" then
        GS.target.hpMult      = tonumber(p[2]) or 1.0
        GS.target.dmgMult     = tonumber(p[3]) or 1.0
        GS.target.spellMult   = tonumber(p[4]) or 1.0
        GS.target.dotMult     = tonumber(p[5]) or 1.0
        GS.target.armorMult   = tonumber(p[6]) or 1.0
        GS.target.intHp       = tonumber(p[7]) or 1.0
        GS.target.intDmg      = tonumber(p[8]) or 1.0
        GS.target.intSpell    = tonumber(p[9]) or 1.0
        GS.target.intDoT      = tonumber(p[10]) or 1.0
        GS.target.intHeal     = tonumber(p[11]) or 1.0
        GS.target.intCoreSp   = tonumber(p[12]) or 1.0
        GS.target.effGoldMult = tonumber(p[13]) or 1.0
        GS.target.cfgGoldMult = tonumber(p[14]) or 1.0
        GS.target.scale       = tonumber(p[15]) or 1.0
        GS.target.maxHp       = tonumber(p[16]) or 0
        GS.target.armor       = tonumber(p[17]) or 0
        GS.target.ap          = tonumber(p[18]) or 0
        RefreshAllViews()

    elseif tag == "TGT3" then
        GS.target.isForceBoss  = (tonumber(p[2]) == 1)
        GS.target.hasSizeOv    = (tonumber(p[3]) == 1)
        GS.target.customSize   = tonumber(p[4]) or 1.0
        GS.target.customBaseLv = tonumber(p[5]) or 0
        RefreshAllViews()

    elseif tag == "QGOLD" then
        ShowQuestGoldToast(tonumber(p[2]) or 0, tonumber(p[3]) or 0)
    end
end

local eventFrame = CreateFrame("Frame")
eventFrame:RegisterEvent("ADDON_LOADED")
eventFrame:RegisterEvent("PLAYER_ENTERING_WORLD")
eventFrame:RegisterEvent("ZONE_CHANGED_NEW_AREA")
eventFrame:RegisterEvent("PLAYER_TARGET_CHANGED")
eventFrame:RegisterEvent("CHAT_MSG_ADDON")

local pendingSyncAt = 0
local pendingTargetSyncAt = 0

local function InitSavedVariables()
    if type(GlobalScalingUIDB) ~= "table" then GlobalScalingUIDB = {} end
    for k, v in pairs(DEFAULT_DB) do
        if GlobalScalingUIDB[k] == nil then GlobalScalingUIDB[k] = v end
    end

    if type(GlobalScalingUIDB.hudPoint) == "table" then
        local hp = GlobalScalingUIDB.hudPoint
        statusHUD:ClearAllPoints()
        statusHUD:SetPoint(hp[1] or "TOPRIGHT", UIParent, hp[3] or "TOPRIGHT", hp[4] or -220, hp[5] or -285)
    end
    if type(GlobalScalingUIDB.panelPoint) == "table" then
        local pp = GlobalScalingUIDB.panelPoint
        panel:ClearAllPoints()
        panel:SetPoint(pp[1] or "CENTER", UIParent, pp[3] or "CENTER", pp[4] or 0, pp[5] or 0)
    end

    UpdateMinimapPosition()
    if GlobalScalingUIDB.showMinimap then minimapBtn:Show() else minimapBtn:Hide() end
    RefreshStatusHUD()
end

eventFrame:SetScript("OnEvent", function(self, event, arg1, arg2)
    if event == "ADDON_LOADED" and arg1 == ADDON_NAME then
        InitSavedVariables()
        SelectTab(1)

    elseif event == "PLAYER_ENTERING_WORLD" then
        pendingSyncAt = GetTime() + 1.8

    elseif event == "ZONE_CHANGED_NEW_AREA" then
        pendingSyncAt = GetTime() + 1.0

    elseif event == "PLAYER_TARGET_CHANGED" then
        if not UnitExists("target") or UnitIsPlayer("target") then
            GS.target.valid = false
            GS.lastTargetGuid = ""
            RefreshAllViews()
        elseif GlobalScalingUIDB and GlobalScalingUIDB.autoTargetSync and GS.synced then
            local g = UnitGUID("target") or ""
            if g ~= "" and g ~= GS.lastTargetGuid then
                GS.lastTargetGuid = g
                pendingTargetSyncAt = GetTime() + 0.25
            end
        end

    elseif event == "CHAT_MSG_ADDON" and arg1 == ADDON_PREFIX then
        HandleAddonMessage(arg2)
    end
end)

eventFrame:SetScript("OnUpdate", function(self, elapsed)
    local now = GetTime()
    if pendingSyncAt > 0 and now >= pendingSyncAt then
        pendingSyncAt = 0
        SendServerCmd(".gscaling sync")
    end
    if pendingTargetSyncAt > 0 and now >= pendingTargetSyncAt then
        pendingTargetSyncAt = 0
        if UnitExists("target") and not UnitIsPlayer("target") then
            SendServerCmd(".gscaling sync target")
        end
    end
    if envBanner:IsShown() and envBanner.hideAt > 0 then
        local rem = envBanner.hideAt - now
        if rem <= 0 then envBanner:Hide() elseif rem < 1.0 then envBanner:SetAlpha(rem) end
    end
    if questToast:IsShown() and questToast.hideAt > 0 then
        local rem = questToast.hideAt - now
        if rem <= 0 then questToast:Hide() elseif rem < 1.0 then questToast:SetAlpha(rem) end
    end
end)

--------------------------------------------------------------------------------
-- 7. Blizzard Interface -> AddOns Options Panel (355px safe width)
--------------------------------------------------------------------------------

do
    local blizzPanel = CreateFrame("Frame", "GSC_InterfaceOptionsPanel", UIParent)
    blizzPanel.name = "Global Scaling"
    UI.blizzPanel = blizzPanel

    local bpTitle = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontNormalLarge")
    bpTitle:SetPoint("TOPLEFT", 16, -16)
    bpTitle:SetText("|cff33ff99Global Scaling UI|r  |cff888888v2.3.0|r")

    local bpSub = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
    bpSub:SetPoint("TOPLEFT", bpTitle, "BOTTOMLEFT", 0, -6)
    bpSub:SetWidth(355)
    bpSub:SetJustifyH("LEFT")
    bpSub:SetText("Companion UI for mod-global-scaling: Playstyle Presets, Independent Stat Multipliers (HP/Damage/Spell), Live Overworld/Instance/Expansion Tuning, Visual Size Overrides Studio, Dynamic Rank Promotion, and Target Inspector.")

    UI.bpStatus = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
    UI.bpStatus:SetPoint("TOPLEFT", bpSub, "BOTTOMLEFT", 0, -10)
    UI.bpStatus:SetWidth(355)
    UI.bpStatus:SetJustifyH("LEFT")
    UI.bpStatus:SetText("Server: Waiting sync...\nZone Base Level: 80 (Fixed)")

    local bpOpenBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpOpenBtn:SetSize(180, 22)
    bpOpenBtn:SetPoint("TOPLEFT", UI.bpStatus, "BOTTOMLEFT", 0, -10)
    bpOpenBtn:SetText("Open Control Panel (/gscale)")
    bpOpenBtn:SetScript("OnClick", function()
        if InterfaceOptionsFrame and InterfaceOptionsFrame:IsShown() then InterfaceOptionsFrame:Hide() end
        RefreshPanelUI(); SelectTab(activeTab); panel:Show()
    end)

    local bpSyncBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpSyncBtn:SetSize(145, 22)
    bpSyncBtn:SetPoint("LEFT", bpOpenBtn, "RIGHT", 8, 0)
    bpSyncBtn:SetText("Resync (.gscaling)")
    bpSyncBtn:SetScript("OnClick", function() SendServerCmd(".gscaling sync"); PrintMsg("Requested fresh sync from server.") end)

    local bpOptHeader = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontNormal")
    bpOptHeader:SetPoint("TOPLEFT", bpOpenBtn, "BOTTOMLEFT", 0, -14)
    bpOptHeader:SetText("Display & Addon Options")

    UI.bpCheckboxes = {}
    local bpCheckboxDefs = {
        { label = "Show Floating Status HUD",                       dbKey = "showHUD", isHUD = true },
        { label = "Lock Floating Status HUD position",              dbKey = "lockHUD" },
        { label = "Auto-inspect targeted creatures in real time",   dbKey = "autoTargetSync" },
        { label = "Show scaling details on creature tooltips",      dbKey = "showUnitTooltip" },
        { label = "Show Zone Scaling Banner on dungeon/raid entry", dbKey = "showEnvBanner" },
        { label = "Show Scaled Max-Level Quest Gold toasts",        dbKey = "showQuestToasts" },
        { label = "Play subtle sound on notifications",             dbKey = "playSounds" },
        { label = "Show Minimap button",                            dbKey = "showMinimap", isMinimap = true },
    }

    for idx, def in ipairs(bpCheckboxDefs) do
        local cb = CreateFrame("CheckButton", "GSC_BlizzOptCB" .. idx, blizzPanel, "UICheckButtonTemplate")
        cb:SetSize(20, 20)
        cb:SetPoint("TOPLEFT", bpOptHeader, "BOTTOMLEFT", 0, -4 - (idx - 1) * 21)
        local lbl = cb:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
        lbl:SetPoint("LEFT", cb, "RIGHT", 4, 0)
        lbl:SetText(def.label)
        cb.dbKey = def.dbKey
        cb:SetScript("OnClick", function(self)
            local val = self:GetChecked() and true or false
            if GlobalScalingUIDB then GlobalScalingUIDB[def.dbKey] = val end
            if def.isMinimap and GSC_MinimapButton then
                if val then GSC_MinimapButton:Show() else GSC_MinimapButton:Hide() end
            end
            if def.isHUD then RefreshStatusHUD() end
            if panel:IsShown() then RefreshPanelUI() end
        end)
        UI.bpCheckboxes[idx] = cb
    end

    local bpDemoBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpDemoBtn:SetSize(165, 22)
    bpDemoBtn:SetPoint("TOPLEFT", bpOptHeader, "BOTTOMLEFT", 0, -178)
    bpDemoBtn:SetText("Preview HUD & Toast")
    bpDemoBtn:SetScript("OnClick", function() UI.btnDemo:Click() end)

    local bpResetBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpResetBtn:SetSize(170, 22)
    bpResetBtn:SetPoint("LEFT", bpDemoBtn, "RIGHT", 8, 0)
    bpResetBtn:SetText("Reset Window Positions")
    bpResetBtn:SetScript("OnClick", function() UI.btnResetPos:Click() end)

    local bpCmdNote = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall")
    bpCmdNote:SetPoint("TOPLEFT", bpDemoBtn, "BOTTOMLEFT", 0, -10)
    bpCmdNote:SetWidth(355)
    bpCmdNote:SetJustifyH("LEFT")
    bpCmdNote:SetText("Slash: /gscale | config | tuning | sizes | target | promote | options | hud | update | sync | demo | minimap")

    RefreshBlizzOptionsPanel = function()
        local syncStr = GS.synced and "|cff40ff80Synced|r" or "|cffffaa00Waiting sync...|r"
        local modStr  = GS.state.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r"
        UI.bpStatus:SetText(string.format("Server: %s   |   Module: %s\nZone Base Level: |cffffd700%d|r (%s)   |   General: %.2fx   |   Areas: %d",
            syncStr, modStr, GS.env.effBaseLvl, GS.env.lvlSource, GS.state.multGen, GS.promote.zoneCount))

        if GlobalScalingUIDB then
            for _, cb in ipairs(UI.bpCheckboxes) do
                cb:SetChecked(GlobalScalingUIDB[cb.dbKey] and true or false)
            end
        end
    end

    blizzPanel:SetScript("OnShow", RefreshBlizzOptionsPanel)
    blizzPanel.refresh = RefreshBlizzOptionsPanel
    InterfaceOptions_AddCategory(blizzPanel)
end

--------------------------------------------------------------------------------
-- 8. Slash Commands (/gscale | /gscaling - avoids conflict with GearScore /gs)
--------------------------------------------------------------------------------

SLASH_GSCUI1 = "/gscale"
SLASH_GSCUI2 = "/gscaling"
SlashCmdList["GSCUI"] = function(msg)
    msg = string.lower(string.gsub(msg or "", "^%s*(.-)%s*$", "%1"))
    local cmd = string.match(msg, "^(%S+)") or ""

    if cmd == "" or cmd == "ui" or cmd == "overview" then
        if panel:IsShown() and cmd == "" then panel:Hide() else RefreshPanelUI(); SelectTab(1); panel:Show() end
    elseif cmd == "config" or cmd == "scaling" or cmd == "set" then
        SelectTab(2); panel:Show()
    elseif cmd == "tuning" or cmd == "tune" or cmd == "ranks" then
        SelectTab(3); panel:Show()
    elseif cmd == "sizes" or cmd == "size" then
        SelectTab(4); panel:Show()
    elseif cmd == "target" or cmd == "inspect" then
        SendServerCmd(".gscaling sync target")
        SelectTab(5); panel:Show()
    elseif cmd == "promote" then
        SelectTab(6); panel:Show()
    elseif cmd == "options" or cmd == "opt" then
        SelectTab(7); panel:Show()
    elseif cmd == "hud" then
        GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD
        RefreshStatusHUD()
        PrintMsg("Floating HUD " .. (GlobalScalingUIDB.showHUD and "shown." or "hidden."))
    elseif cmd == "update" then
        SendServerCmd(".gscaling update")
    elseif cmd == "sync" then
        SendServerCmd(".gscaling sync")
        PrintMsg("Sync requested.")
    elseif cmd == "demo" then
        UI.btnDemo:Click()
    elseif cmd == "minimap" then
        GlobalScalingUIDB.showMinimap = not GlobalScalingUIDB.showMinimap
        if GlobalScalingUIDB.showMinimap then minimapBtn:Show() else minimapBtn:Hide() end
        PrintMsg("Minimap button " .. (GlobalScalingUIDB.showMinimap and "shown." or "hidden."))
    else
        PrintMsg("Commands: /gscale | config | tuning | sizes | target | promote | options | hud | update | sync | demo | minimap")
    end
end
