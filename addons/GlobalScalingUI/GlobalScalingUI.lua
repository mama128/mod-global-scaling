--------------------------------------------------------------------------------
-- GlobalScalingUI (WoW 3.3.5a Companion Addon for mod-global-scaling)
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
    [2] = "RareElite (2)",
    [3] = "Boss / Skull (3)",
    [4] = "Rare (4)",
    [5] = "Trigger (5)",
}

local RANK_INST_LABELS = {
    [0] = "Trash (0)",
    [1] = "Commander (1)",
    [2] = "BossNonSkull (2)",
    [3] = "BossSkull (3)",
    [4] = "Trash/Rare (4)",
    [5] = "Trigger (5)",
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
        valid       = false,
        guidRaw     = "",
        entry       = 0,
        diffEntry   = 0,
        envType     = 0,
        isCustom    = false,
        isElemMelee = false,
        isExcluded  = false,
        nativeRank  = 0,
        effRank     = 0,
        nativeLvl   = 0,
        liveLvl     = 0,
        lvlBonus    = 0,
        rankSource  = "Native",
        name        = "",
        hpMult      = 1.0,
        dmgMult     = 1.0,
        spellMult   = 1.0,
        dotMult     = 1.0,
        armorMult   = 1.0,
        intHp       = 1.0,
        intDmg      = 1.0,
        intSpell    = 1.0,
        intDoT      = 1.0,
        intHeal     = 1.0,
        intCoreSp   = 1.0,
        effGoldMult = 1.0,
        cfgGoldMult = 1.0,
        scale       = 1.0,
        maxHp       = 0,
        armor       = 0,
        ap          = 0,
    },
    lastBannerMapId = -1,
    lastTargetGuid  = "",
    demoMode        = false,
}

-- Central widget registry (keeps chunk well below Lua 5.1's 200-local limit)
local UI = {}

--------------------------------------------------------------------------------
-- Utility helpers (WoW 3.3.5a Lua 5.1 safe)
--------------------------------------------------------------------------------

local function PrintMsg(msg)
    DEFAULT_CHAT_FRAME:AddMessage("|cff33ff99[GS]|r " .. tostring(msg))
end

local function SafePlaySound(soundName)
    if GlobalScalingUIDB and GlobalScalingUIDB.playSounds and soundName then
        pcall(PlaySound, soundName)
    end
end

local function SendServerCmd(cmd)
    if not cmd or cmd == "" then
        return
    end
    SendChatMessage(cmd, "SAY")
end

local function ParseInputNumber(editBox, minVal, maxVal, isInt)
    local raw = (editBox and editBox:GetText()) or ""
    raw = string.gsub(raw, ",", ".")
    raw = string.gsub(raw, "^%s*(.-)%s*$", "%1")
    local num = tonumber(raw)
    if not num then
        return nil
    end
    if isInt then
        num = math.floor(num + 0.5)
    end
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
        if onSubmit then
            onSubmit(self)
        end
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
    if n >= 1000000 then
        return string.format("%.2fM", n / 1000000)
    elseif n >= 10000 then
        return string.format("%.1fk", n / 1000)
    end
    return tostring(n)
end

local function GetDiffLabel(envType, diff)
    if envType == 1 then
        return (diff == 1) and "Heroic" or "Normal"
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
-- 1. Movable Compact Floating Status HUD
--------------------------------------------------------------------------------

local statusHUD = CreateFrame("Frame", "GSC_StatusHUD", UIParent)
statusHUD:SetSize(244, 114)
statusHUD:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -220, -285)
statusHUD:SetFrameStrata("MEDIUM")
statusHUD:SetClampedToScreen(true)
statusHUD:EnableMouse(true)
statusHUD:SetMovable(true)
statusHUD:RegisterForDrag("LeftButton")
ApplyBackdrop(statusHUD, 0.90, 0.25, 0.85, 0.55)
statusHUD:Hide()

statusHUD:SetScript("OnDragStart", function(self)
    if GlobalScalingUIDB and GlobalScalingUIDB.lockHUD then
        return
    end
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
        if GlobalScalingUIDB then
            GlobalScalingUIDB.showHUD = false
        end
        statusHUD:Hide()
        if RefreshPanelUI then RefreshPanelUI() end
        if RefreshBlizzOptionsPanel then RefreshBlizzOptionsPanel() end
    end)

    UI.hudLine1 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine1:SetPoint("TOPLEFT", 10, -26)
    UI.hudLine1:SetPoint("TOPRIGHT", -10, -26)
    UI.hudLine1:SetJustifyH("LEFT")

    UI.hudLine2 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine2:SetPoint("TOPLEFT", 10, -42)
    UI.hudLine2:SetPoint("TOPRIGHT", -10, -42)
    UI.hudLine2:SetJustifyH("LEFT")

    UI.hudLine3 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.hudLine3:SetPoint("TOPLEFT", 10, -58)
    UI.hudLine3:SetPoint("TOPRIGHT", -10, -58)
    UI.hudLine3:SetJustifyH("LEFT")

    UI.hudLine4 = statusHUD:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
    UI.hudLine4:SetPoint("TOPLEFT", 10, -73)
    UI.hudLine4:SetPoint("TOPRIGHT", -10, -73)
    UI.hudLine4:SetJustifyH("LEFT")

    UI.hudPanelBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    UI.hudPanelBtn:SetSize(68, 18)
    UI.hudPanelBtn:SetPoint("BOTTOMLEFT", 8, 7)
    UI.hudPanelBtn:SetText("Panel")

    local hudUpdateBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    hudUpdateBtn:SetSize(74, 18)
    hudUpdateBtn:SetPoint("LEFT", UI.hudPanelBtn, "RIGHT", 4, 0)
    hudUpdateBtn:SetText("Update")
    hudUpdateBtn:SetScript("OnClick", function()
        SendServerCmd(".gscaling update")
    end)

    UI.hudQuickPromoteBtn = CreateFrame("Button", nil, statusHUD, "UIPanelButtonTemplate")
    UI.hudQuickPromoteBtn:SetSize(76, 18)
    UI.hudQuickPromoteBtn:SetPoint("LEFT", hudUpdateBtn, "RIGHT", 4, 0)
    UI.hudQuickPromoteBtn:SetText("Area +")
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
    UI.hudHeader:SetText("|cff33ff99Global Scaling:|r " .. stateTag .. (GS.demoMode and " |cffffd700(Demo)|r" or ""))

    local e = GS.env
    local zone = GetRealZoneText() or ("Map #" .. tostring(e.mapId))
    local envName = ENV_LABELS[e.envType] or "World"
    if e.isExcluded then
        UI.hudLine1:SetText(string.format("%s |cffff6666(Excluded)|r", zone))
    elseif not e.isActiveHere then
        UI.hudLine1:SetText(string.format("%s |cff999999(%s - Paused)|r", zone, envName))
    else
        UI.hudLine1:SetText(string.format("%s |cff99ccff(%s)|r", zone, envName))
    end

    UI.hudLine2:SetText(string.format("Base Lv: |cffffd700%d|r  |  Mode: |cff66eeff%s|r  |  %.2fx",
        e.effBaseLvl or 80, e.lvlSource or "Fixed", GS.state.multGen or 1.0))

    local p = GS.promote
    local promoParts = {}
    if p.dynOn and p.trash then table.insert(promoParts, "Trash>Elite") end
    if p.dynOn and p.elite then table.insert(promoParts, "Elite>Boss") end
    if p.zoneCount > 0 then table.insert(promoParts, tostring(p.zoneCount) .. " Area(s)") end
    if #promoParts > 0 then
        UI.hudLine3:SetText("|cffffaa33Promote:|r " .. table.concat(promoParts, ", "))
        UI.hudQuickPromoteBtn:SetText("Clear")
    else
        UI.hudLine3:SetText("|cff888888Promote: OFF|r")
        UI.hudQuickPromoteBtn:SetText("Area +")
    end

    local t = GS.target
    if t.valid and UnitExists("target") then
        UI.hudLine4:SetText(string.format("|cffffffffTgt:|r %d->%d | HP %.1fx | Dmg %.1fx | G %.1fx",
            t.nativeLvl, t.liveLvl, t.hpMult * t.intHp, t.dmgMult * t.intDmg, t.effGoldMult))
    else
        UI.hudLine4:SetText(string.format("|cffaaaaaaQXP: %s | Gold: %s (<=%.0fx)|r",
            GS.state.qXpOn and "ON" or "OFF", GS.state.goldOn and "ON" or "OFF", GS.state.goldMaxR or 20))
    end
end

--------------------------------------------------------------------------------
-- 2. Discreet Zone Entry Banner & Scaled Quest Gold Toast
--------------------------------------------------------------------------------

local envBanner = CreateFrame("Frame", "GSC_EnvBanner", UIParent)
envBanner:SetSize(380, 44)
envBanner:SetPoint("TOP", UIParent, "TOP", 0, -118)
envBanner:SetFrameStrata("MEDIUM")
ApplyBackdrop(envBanner, 0.88, 0.25, 0.85, 0.55)
envBanner:Hide()

UI.envBannerTitle = envBanner:CreateFontString(nil, "OVERLAY", "GameFontNormal")
UI.envBannerTitle:SetPoint("TOP", 0, -6)

UI.envBannerSub = envBanner:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
UI.envBannerSub:SetPoint("BOTTOM", 0, 7)

envBanner.hideAt = 0

ShowEnvBanner = function()
    if not GlobalScalingUIDB or not GlobalScalingUIDB.showEnvBanner then
        return
    end
    local e = GS.env
    if e.envType ~= 1 and e.envType ~= 2 then
        return
    end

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
            extra = string.format("  |  Leader: %s (Lv %d)", e.instLeaderName, e.instLeaderLvl)
        end
        UI.envBannerSub:SetText(string.format("Base Lv |cffffd700%d|r (%s)  |  Gen %.2fx%s",
            e.effBaseLvl, e.lvlSource, GS.state.multGen, extra))
    end

    envBanner.hideAt = GetTime() + 5.5
    envBanner:SetAlpha(1.0)
    envBanner:Show()
end

local questToast = CreateFrame("Button", "GSC_QuestGoldToast", UIParent)
questToast:SetSize(270, 48)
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
    if not GlobalScalingUIDB or not GlobalScalingUIDB.showQuestToasts then
        return
    end
    UI.qtBody:SetText("+" .. FormatCopper(bonusCopper) .. ((questId and questId > 0) and ("  |cff999999(Q#" .. tostring(questId) .. ")|r") or ""))
    questToast.hideAt = GetTime() + 6.0
    questToast:SetAlpha(1.0)
    questToast:Show()
    SafePlaySound("LOOTWINDOWCOINSOUND")
end

--------------------------------------------------------------------------------
-- 3. Main Control Panel (Overview | Config | Target | Promote | Options)
--------------------------------------------------------------------------------

local panel = CreateFrame("Frame", "GSC_MainPanel", UIParent)
panel:SetSize(416, 464)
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
    panelTitle:SetText("|cff33ff99Global Scaling|r")

    UI.panelSyncLabel = panel:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    UI.panelSyncLabel:SetPoint("TOPRIGHT", -34, -15)
    UI.panelSyncLabel:SetText("|cffffaa00Syncing...|r")

    local panelCloseBtn = CreateFrame("Button", nil, panel, "UIPanelCloseButton")
    panelCloseBtn:SetPoint("TOPRIGHT", -4, -4)
end

-- Tab Bar (5 tabs)
local activeTab   = 1
local tabContents = {}
local tabButtons  = {}

SelectTab = function(idx)
    activeTab = idx
    for i = 1, 5 do
        if tabContents[i] then
            if i == idx then tabContents[i]:Show() else tabContents[i]:Hide() end
        end
        if tabButtons[i] then
            if i == idx then tabButtons[i]:Disable() else tabButtons[i]:Enable() end
        end
    end
    if RefreshPanelUI then
        RefreshPanelUI()
    end
end

do
    local tabNames = { "Overview", "Config", "Target", "Promote", "Options" }
    for i = 1, 5 do
        local tb = CreateFrame("Button", nil, panel, "UIPanelButtonTemplate")
        tb:SetSize(74, 22)
        tb:SetPoint("TOPLEFT", 14 + (i - 1) * 78, -36)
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
    if panel:IsShown() then
        panel:Hide()
    else
        RefreshPanelUI()
        SelectTab(activeTab)
        panel:Show()
    end
end)

--- TAB 1: Overview (Engine Status + Dynamic Follow Tracking + Quick Actions) ---
do
    local tab1 = tabContents[1]

    local ovBox = CreateFrame("Frame", nil, tab1)
    ovBox:SetPoint("TOPLEFT", 2, -2)
    ovBox:SetPoint("TOPRIGHT", -2, -2)
    ovBox:SetHeight(106)
    ApplyBackdrop(ovBox, 0.72, 0.20, 0.55, 0.45)

    local ovKeys = { "ovStatusLine", "ovZoneLine", "ovLevelsLine", "ovMultsLine", "ovRewardsLine", "ovVisualLine" }
    for idx, k in ipairs(ovKeys) do
        local fs = ovBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -7 - (idx - 1) * 16)
        fs:SetPoint("TOPRIGHT", -8, -7 - (idx - 1) * 16)
        fs:SetJustifyH("LEFT")
        UI[k] = fs
    end

    local flHeader = tab1:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    flHeader:SetPoint("TOPLEFT", 4, -114)
    flHeader:SetText("Dynamic Level Tracking (FollowPlayer & Instance Leader)")

    local flBox = CreateFrame("Frame", nil, tab1)
    flBox:SetPoint("TOPLEFT", 2, -130)
    flBox:SetPoint("TOPRIGHT", -2, -130)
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
    btnFollowMe:SetSize(92, 22)
    btnFollowMe:SetPoint("TOPLEFT", 4, -190)
    btnFollowMe:SetText("Follow Me")
    btnFollowMe:SetScript("OnClick", function() SendServerCmd(".gscaling follow me") end)

    local btnFollowOff = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowOff:SetSize(92, 22)
    btnFollowOff:SetPoint("LEFT", btnFollowMe, "RIGHT", 5, 0)
    btnFollowOff:SetText("Follow Off")
    btnFollowOff:SetScript("OnClick", function() SendServerCmd(".gscaling follow off") end)

    UI.btnFollowLeader = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFollowLeader:SetSize(106, 22)
    UI.btnFollowLeader:SetPoint("LEFT", btnFollowOff, "RIGHT", 5, 0)
    UI.btnFollowLeader:SetText("Leader: OFF")
    UI.btnFollowLeader:SetScript("OnClick", function() SendServerCmd(".gscaling follow leader") end)

    local btnFollowStatus = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowStatus:SetSize(78, 22)
    btnFollowStatus:SetPoint("LEFT", UI.btnFollowLeader, "RIGHT", 5, 0)
    btnFollowStatus:SetText("Status")
    btnFollowStatus:SetScript("OnClick", function() SendServerCmd(".gscaling follow status") end)

    local followNameLabel = tab1:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    followNameLabel:SetPoint("TOPLEFT", 6, -220)
    followNameLabel:SetText("Player:")

    UI.followNameBox = CreateFrame("EditBox", "GSC_FollowNameBox", tab1, "InputBoxTemplate")
    UI.followNameBox:SetSize(156, 20)
    UI.followNameBox:SetPoint("LEFT", followNameLabel, "RIGHT", 8, 0)
    UI.followNameBox:SetAutoFocus(false)
    UI.followNameBox:SetMaxLetters(24)
    UI.followNameBox:SetScript("OnEscapePressed", function(self) self:ClearFocus() end)

    local btnFollowName = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowName:SetSize(84, 22)
    btnFollowName:SetPoint("LEFT", UI.followNameBox, "RIGHT", 6, 0)
    btnFollowName:SetText("Follow")
    btnFollowName:SetScript("OnClick", function()
        local nm = string.gsub(UI.followNameBox:GetText() or "", "^%s*(.-)%s*$", "%1")
        if nm ~= "" then
            SendServerCmd(".gscaling follow " .. nm)
        else
            PrintMsg("Enter a player name or click 'Use Target'.")
        end
    end)

    local btnFollowTarget = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFollowTarget:SetSize(86, 22)
    btnFollowTarget:SetPoint("LEFT", btnFollowName, "RIGHT", 5, 0)
    btnFollowTarget:SetText("Use Target")
    btnFollowTarget:SetScript("OnClick", function()
        if UnitExists("target") and UnitIsPlayer("target") then
            local nm = UnitName("target")
            if nm and nm ~= "" then
                UI.followNameBox:SetText(nm)
                SendServerCmd(".gscaling follow " .. nm)
            end
        else
            PrintMsg("Target a player first.")
        end
    end)

    -- Live Follow Scope & Radius Controls (zero .conf edits needed)
    UI.btnFpOW = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpOW:SetSize(84, 20)
    UI.btnFpOW:SetPoint("TOPLEFT", 4, -244)
    UI.btnFpOW:SetScript("OnClick", function() SendServerCmd(".gscaling set fpow") end)

    UI.btnFpDun = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpDun:SetSize(88, 20)
    UI.btnFpDun:SetPoint("LEFT", UI.btnFpOW, "RIGHT", 4, 0)
    UI.btnFpDun:SetScript("OnClick", function() SendServerCmd(".gscaling set fpdun") end)

    UI.btnFpRaid = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpRaid:SetSize(90, 20)
    UI.btnFpRaid:SetPoint("LEFT", UI.btnFpDun, "RIGHT", 4, 0)
    UI.btnFpRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set fpraid") end)

    UI.btnFpOnlyAround = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpOnlyAround:SetSize(110, 20)
    UI.btnFpOnlyAround:SetPoint("LEFT", UI.btnFpRaid, "RIGHT", 4, 0)
    UI.btnFpOnlyAround:SetScript("OnClick", function() SendServerCmd(".gscaling set fponlyaround") end)

    UI.btnFpFallback = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnFpFallback:SetSize(116, 20)
    UI.btnFpFallback:SetPoint("TOPLEFT", 4, -268)
    UI.btnFpFallback:SetScript("OnClick", function() SendServerCmd(".gscaling set fpfallback") end)

    UI.btnIlPrio = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    UI.btnIlPrio:SetSize(116, 20)
    UI.btnIlPrio:SetPoint("LEFT", UI.btnFpFallback, "RIGHT", 4, 0)
    UI.btnIlPrio:SetScript("OnClick", function() SendServerCmd(".gscaling set ilprio") end)

    local fpRadLbl = tab1:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    fpRadLbl:SetPoint("LEFT", UI.btnIlPrio, "RIGHT", 8, 0)
    fpRadLbl:SetText("Rad:")

    local function SubmitFpRadius()
        local r = ParseInputNumber(UI.fpRadBox, 20, 1000, true)
        if r then
            SendServerCmd(".gscaling set fpradius " .. tostring(r))
        end
    end

    UI.fpRadBox = CreateNumericBox(tab1, "GSC_FpRadiusBox", 48, 4, SubmitFpRadius)
    UI.fpRadBox:SetPoint("LEFT", fpRadLbl, "RIGHT", 6, 0)

    local btnFpRadSet = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnFpRadSet:SetSize(44, 20)
    btnFpRadSet:SetPoint("LEFT", UI.fpRadBox, "RIGHT", 4, 0)
    btnFpRadSet:SetText("Set")
    btnFpRadSet:SetScript("OnClick", SubmitFpRadius)

    local actHeader = tab1:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    actHeader:SetPoint("TOPLEFT", 4, -298)
    actHeader:SetText("Quick Scaling Actions")

    local btnToggleMod = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnToggleMod:SetSize(124, 22)
    btnToggleMod:SetPoint("TOPLEFT", 4, -316)
    btnToggleMod:SetText("Toggle ON/OFF")
    btnToggleMod:SetScript("OnClick", function() SendServerCmd(".gscaling toggle") end)

    local btnUpdateNear = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnUpdateNear:SetSize(124, 22)
    btnUpdateNear:SetPoint("LEFT", btnToggleMod, "RIGHT", 6, 0)
    btnUpdateNear:SetText("Update Nearby")
    btnUpdateNear:SetScript("OnClick", function() SendServerCmd(".gscaling update") end)

    local btnShowHUD = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnShowHUD:SetSize(124, 22)
    btnShowHUD:SetPoint("LEFT", btnUpdateNear, "RIGHT", 6, 0)
    btnShowHUD:SetText("Toggle HUD")
    btnShowHUD:SetScript("OnClick", function()
        if GlobalScalingUIDB then
            GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD
        end
        RefreshStatusHUD()
        RefreshPanelUI()
    end)

    local btnModInfo = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnModInfo:SetSize(124, 22)
    btnModInfo:SetPoint("TOPLEFT", 4, -344)
    btnModInfo:SetText("Chat Info")
    btnModInfo:SetScript("OnClick", function() SendServerCmd(".gscaling info") end)

    local btnResyncNow = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnResyncNow:SetSize(124, 22)
    btnResyncNow:SetPoint("LEFT", btnModInfo, "RIGHT", 6, 0)
    btnResyncNow:SetText("Resync Now")
    btnResyncNow:SetScript("OnClick", function()
        SendServerCmd(".gscaling sync")
        PrintMsg("Requested fresh sync from server.")
    end)

    local btnReloadCfg = CreateFrame("Button", nil, tab1, "UIPanelButtonTemplate")
    btnReloadCfg:SetSize(124, 22)
    btnReloadCfg:SetPoint("LEFT", btnResyncNow, "RIGHT", 6, 0)
    btnReloadCfg:SetText(".reload config")
    btnReloadCfg:SetScript("OnClick", function()
        SendServerCmd(".reload config")
    end)
end

--- TAB 2: Live Config (RAM-Only Admin Tuning - Levels, Multipliers, Toggles) ---
do
    local tab2 = tabContents[2]

    -- Section 1: Fixed Base Levels
    local lvlHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    lvlHdr:SetPoint("TOPLEFT", 4, -2)
    lvlHdr:SetText("Fixed Base Levels (0 = Native, Upward-Only)")

    local function MakeLevelControl(xPos, label, boxName, uiKey, cmdKey)
        local lbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        lbl:SetPoint("TOPLEFT", xPos, -24)
        lbl:SetText(label)

        local function Submit()
            local v = ParseInputNumber(UI[uiKey], 0, 255, true)
            if v ~= nil then
                SendServerCmd(".gscaling set " .. cmdKey .. " " .. tostring(v))
            end
        end

        local eb = CreateNumericBox(tab2, boxName, 36, 3, Submit)
        eb:SetPoint("LEFT", lbl, "RIGHT", 6, 0)
        UI[uiKey] = eb

        local btn = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        btn:SetSize(38, 20)
        btn:SetPoint("LEFT", eb, "RIGHT", 3, 0)
        btn:SetText("Set")
        btn:SetScript("OnClick", Submit)
    end

    MakeLevelControl(4,   "OW:",   "GSC_CfgOwLvl",   "cfgOwLvlBox",   "owlevel")
    MakeLevelControl(134, "Dun:",  "GSC_CfgDunLvl",  "cfgDunLvlBox",  "dunlevel")
    MakeLevelControl(264, "Raid:", "GSC_CfgRaidLvl", "cfgRaidLvlBox", "raidlevel")

    local lvlPresets = {
        { label = "All: 0 (Native)", val = 0  },
        { label = "All: Lv 60",      val = 60 },
        { label = "All: Lv 70",      val = 70 },
        { label = "All: Lv 80",      val = 80 },
    }
    for i, def in ipairs(lvlPresets) do
        local b = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        b:SetSize(92, 20)
        b:SetPoint("TOPLEFT", 4 + (i - 1) * 96, -48)
        b:SetText(def.label)
        b:SetScript("OnClick", function()
            SendServerCmd(".gscaling set alllevels " .. tostring(def.val))
        end)
    end

    -- Section 2: Difficulty & Elemental Multipliers
    local multHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    multHdr:SetPoint("TOPLEFT", 4, -78)
    multHdr:SetText("Difficulty & Elemental Multipliers")

    -- General Mult row
    local genLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    genLbl:SetPoint("TOPLEFT", 4, -100)
    genLbl:SetText("General:")

    local function SubmitMultGen()
        local v = ParseInputNumber(UI.cfgMultGenBox, 0.05, 20.0, false)
        if v then SendServerCmd(string.format(".gscaling set multgen %.2f", v)) end
    end

    local btnGenMinus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnGenMinus:SetSize(22, 20)
    btnGenMinus:SetPoint("TOPLEFT", 68, -96)
    btnGenMinus:SetText("-")
    btnGenMinus:SetScript("OnClick", function()
        local nv = math.max(0.10, (GS.state.multGen or 1.0) - 0.10)
        SendServerCmd(string.format(".gscaling set multgen %.2f", nv))
    end)

    UI.cfgMultGenBox = CreateNumericBox(tab2, "GSC_CfgMultGen", 44, 5, SubmitMultGen)
    UI.cfgMultGenBox:SetPoint("LEFT", btnGenMinus, "RIGHT", 6, 0)

    local btnGenPlus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnGenPlus:SetSize(22, 20)
    btnGenPlus:SetPoint("LEFT", UI.cfgMultGenBox, "RIGHT", 4, 0)
    btnGenPlus:SetText("+")
    btnGenPlus:SetScript("OnClick", function()
        local nv = math.min(20.0, (GS.state.multGen or 1.0) + 0.10)
        SendServerCmd(string.format(".gscaling set multgen %.2f", nv))
    end)

    local btnGenSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnGenSet:SetSize(38, 20)
    btnGenSet:SetPoint("LEFT", btnGenPlus, "RIGHT", 3, 0)
    btnGenSet:SetText("Set")
    btnGenSet:SetScript("OnClick", SubmitMultGen)

    local genPresets = { 0.5, 1.0, 1.5, 2.0 }
    for i, pv in ipairs(genPresets) do
        local b = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        b:SetSize(42, 20)
        b:SetPoint("TOPLEFT", 214 + (i - 1) * 44, -96)
        b:SetText(string.format("%.1fx", pv))
        b:SetScript("OnClick", function()
            SendServerCmd(string.format(".gscaling set multgen %.2f", pv))
        end)
    end

    -- Overworld Mult row
    local owmLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    owmLbl:SetPoint("TOPLEFT", 4, -126)
    owmLbl:SetText("Overworld:")

    local function SubmitMultOW()
        local v = ParseInputNumber(UI.cfgMultOWBox, 0.05, 20.0, false)
        if v then SendServerCmd(string.format(".gscaling set multow %.2f", v)) end
    end

    local btnOwMinus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnOwMinus:SetSize(22, 20)
    btnOwMinus:SetPoint("TOPLEFT", 68, -122)
    btnOwMinus:SetText("-")
    btnOwMinus:SetScript("OnClick", function()
        local nv = math.max(0.10, (GS.state.multOW or 1.0) - 0.10)
        SendServerCmd(string.format(".gscaling set multow %.2f", nv))
    end)

    UI.cfgMultOWBox = CreateNumericBox(tab2, "GSC_CfgMultOW", 44, 5, SubmitMultOW)
    UI.cfgMultOWBox:SetPoint("LEFT", btnOwMinus, "RIGHT", 6, 0)

    local btnOwPlus = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnOwPlus:SetSize(22, 20)
    btnOwPlus:SetPoint("LEFT", UI.cfgMultOWBox, "RIGHT", 4, 0)
    btnOwPlus:SetText("+")
    btnOwPlus:SetScript("OnClick", function()
        local nv = math.min(20.0, (GS.state.multOW or 1.0) + 0.10)
        SendServerCmd(string.format(".gscaling set multow %.2f", nv))
    end)

    local btnOwSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnOwSet:SetSize(38, 20)
    btnOwSet:SetPoint("LEFT", btnOwPlus, "RIGHT", 3, 0)
    btnOwSet:SetText("Set")
    btnOwSet:SetScript("OnClick", SubmitMultOW)

    for i, pv in ipairs(genPresets) do
        local b = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
        b:SetSize(42, 20)
        b:SetPoint("TOPLEFT", 214 + (i - 1) * 44, -122)
        b:SetText(string.format("%.1fx", pv))
        b:SetScript("OnClick", function()
            SendServerCmd(string.format(".gscaling set multow %.2f", pv))
        end)
    end

    -- Elemental Armor-Bypass row
    local emLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    emLbl:SetPoint("TOPLEFT", 4, -152)
    emLbl:SetText("Elem Melee:")

    local function SubmitElemM()
        local v = ParseInputNumber(UI.cfgElemMBox, 0.05, 5.0, false)
        if v then SendServerCmd(string.format(".gscaling set elemmelee %.2f", v)) end
    end

    UI.cfgElemMBox = CreateNumericBox(tab2, "GSC_CfgElemM", 44, 5, SubmitElemM)
    UI.cfgElemMBox:SetPoint("LEFT", emLbl, "RIGHT", 8, 0)

    local btnEmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnEmSet:SetSize(38, 20)
    btnEmSet:SetPoint("LEFT", UI.cfgElemMBox, "RIGHT", 4, 0)
    btnEmSet:SetText("Set")
    btnEmSet:SetScript("OnClick", SubmitElemM)

    local ewLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    ewLbl:SetPoint("TOPLEFT", 198, -152)
    ewLbl:SetText("Elem Wpn:")

    local function SubmitElemW()
        local v = ParseInputNumber(UI.cfgElemWBox, 0.05, 5.0, false)
        if v then SendServerCmd(string.format(".gscaling set elemweapon %.2f", v)) end
    end

    UI.cfgElemWBox = CreateNumericBox(tab2, "GSC_CfgElemW", 44, 5, SubmitElemW)
    UI.cfgElemWBox:SetPoint("LEFT", ewLbl, "RIGHT", 8, 0)

    local btnEwSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnEwSet:SetSize(38, 20)
    btnEwSet:SetPoint("LEFT", UI.cfgElemWBox, "RIGHT", 4, 0)
    btnEwSet:SetText("Set")
    btnEwSet:SetScript("OnClick", SubmitElemW)

    -- Section 3: Environments & Visual Overrides
    local envHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    envHdr:SetPoint("TOPLEFT", 4, -178)
    envHdr:SetText("Environments & Visual Overrides")

    UI.btnCfgDun = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgDun:SetSize(124, 22)
    UI.btnCfgDun:SetPoint("TOPLEFT", 4, -196)
    UI.btnCfgDun:SetScript("OnClick", function() SendServerCmd(".gscaling set dungeons") end)

    UI.btnCfgRaid = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgRaid:SetSize(124, 22)
    UI.btnCfgRaid:SetPoint("LEFT", UI.btnCfgDun, "RIGHT", 6, 0)
    UI.btnCfgRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set raids") end)

    UI.btnCfgBG = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgBG:SetSize(124, 22)
    UI.btnCfgBG:SetPoint("LEFT", UI.btnCfgRaid, "RIGHT", 6, 0)
    UI.btnCfgBG:SetScript("OnClick", function() SendServerCmd(".gscaling set bg") end)

    UI.btnCfgVisRank = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgVisRank:SetSize(92, 22)
    UI.btnCfgVisRank:SetPoint("TOPLEFT", 4, -222)
    UI.btnCfgVisRank:SetScript("OnClick", function() SendServerCmd(".gscaling set visualrank") end)

    UI.btnCfgSizeOW = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgSizeOW:SetSize(92, 22)
    UI.btnCfgSizeOW:SetPoint("LEFT", UI.btnCfgVisRank, "RIGHT", 4, 0)
    UI.btnCfgSizeOW:SetScript("OnClick", function() SendServerCmd(".gscaling set sizeow") end)

    UI.btnCfgSizeMap = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgSizeMap:SetSize(94, 22)
    UI.btnCfgSizeMap:SetPoint("LEFT", UI.btnCfgSizeOW, "RIGHT", 4, 0)
    UI.btnCfgSizeMap:SetScript("OnClick", function() SendServerCmd(".gscaling set sizemaps") end)

    UI.btnCfgSizeFr = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgSizeFr:SetSize(94, 22)
    UI.btnCfgSizeFr:SetPoint("LEFT", UI.btnCfgSizeMap, "RIGHT", 4, 0)
    UI.btnCfgSizeFr:SetScript("OnClick", function() SendServerCmd(".gscaling set sizefriendly") end)

    -- Section 4: Quest XP & Loot Gold Scaling
    local rewHdr = tab2:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    rewHdr:SetPoint("TOPLEFT", 4, -252)
    rewHdr:SetText("Quest XP & Loot Gold Scaling")

    UI.btnCfgQXP = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQXP:SetSize(124, 22)
    UI.btnCfgQXP:SetPoint("TOPLEFT", 4, -270)
    UI.btnCfgQXP:SetScript("OnClick", function() SendServerCmd(".gscaling set questxp") end)

    UI.btnCfgQMaxG = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQMaxG:SetSize(124, 22)
    UI.btnCfgQMaxG:SetPoint("LEFT", UI.btnCfgQXP, "RIGHT", 6, 0)
    UI.btnCfgQMaxG:SetScript("OnClick", function() SendServerCmd(".gscaling set questmaxgold") end)

    UI.btnCfgQVis = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgQVis:SetSize(124, 22)
    UI.btnCfgQVis:SetPoint("LEFT", UI.btnCfgQMaxG, "RIGHT", 6, 0)
    UI.btnCfgQVis:SetScript("OnClick", function() SendServerCmd(".gscaling set questvisual") end)

    local qxmLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    qxmLbl:SetPoint("TOPLEFT", 4, -300)
    qxmLbl:SetText("QXP Mult:")

    local function SubmitQxpMult()
        local v = ParseInputNumber(UI.cfgQxpMultBox, 0.0, 20.0, false)
        if v ~= nil then SendServerCmd(string.format(".gscaling set questxpmult %.2f", v)) end
    end

    UI.cfgQxpMultBox = CreateNumericBox(tab2, "GSC_CfgQxpMult", 44, 5, SubmitQxpMult)
    UI.cfgQxpMultBox:SetPoint("LEFT", qxmLbl, "RIGHT", 8, 0)

    local btnQxmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnQxmSet:SetSize(38, 20)
    btnQxmSet:SetPoint("LEFT", UI.cfgQxpMultBox, "RIGHT", 4, 0)
    btnQxmSet:SetText("Set")
    btnQxmSet:SetScript("OnClick", SubmitQxpMult)

    local qgmLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    qgmLbl:SetPoint("TOPLEFT", 190, -300)
    qgmLbl:SetText("MaxGold:")

    local function SubmitQGoldMult()
        local v = ParseInputNumber(UI.cfgQGoldMultBox, 0.0, 20.0, false)
        if v ~= nil then SendServerCmd(string.format(".gscaling set questgoldmult %.2f", v)) end
    end

    UI.cfgQGoldMultBox = CreateNumericBox(tab2, "GSC_CfgQGoldMult", 44, 5, SubmitQGoldMult)
    UI.cfgQGoldMultBox:SetPoint("LEFT", qgmLbl, "RIGHT", 8, 0)

    local btnQgmSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnQgmSet:SetSize(38, 20)
    btnQgmSet:SetPoint("LEFT", UI.cfgQGoldMultBox, "RIGHT", 4, 0)
    btnQgmSet:SetText("Set")
    btnQgmSet:SetScript("OnClick", SubmitQGoldMult)

    UI.btnCfgGold = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    UI.btnCfgGold:SetSize(134, 22)
    UI.btnCfgGold:SetPoint("TOPLEFT", 4, -324)
    UI.btnCfgGold:SetScript("OnClick", function() SendServerCmd(".gscaling set gold") end)

    local gmrLbl = tab2:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    gmrLbl:SetPoint("LEFT", UI.btnCfgGold, "RIGHT", 14, 0)
    gmrLbl:SetText("Gold MaxRatio:")

    local function SubmitGoldMaxR()
        local v = ParseInputNumber(UI.cfgGoldMaxRBox, 1.0, 100.0, false)
        if v then SendServerCmd(string.format(".gscaling set goldmaxratio %.1f", v)) end
    end

    UI.cfgGoldMaxRBox = CreateNumericBox(tab2, "GSC_CfgGoldMaxR", 46, 5, SubmitGoldMaxR)
    UI.cfgGoldMaxRBox:SetPoint("LEFT", gmrLbl, "RIGHT", 8, 0)

    local btnGmrSet = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnGmrSet:SetSize(42, 20)
    btnGmrSet:SetPoint("LEFT", UI.cfgGoldMaxRBox, "RIGHT", 4, 0)
    btnGmrSet:SetText("Set")
    btnGmrSet:SetScript("OnClick", SubmitGoldMaxR)

    local cfgFoot = tab2:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    cfgFoot:SetPoint("TOPLEFT", 4, -354)
    cfgFoot:SetWidth(256)
    cfgFoot:SetJustifyH("LEFT")
    cfgFoot:SetText("RAM-only live tuning (Admin). Changes apply immediately without touching .conf.")

    local btnRestoreConf = CreateFrame("Button", nil, tab2, "UIPanelButtonTemplate")
    btnRestoreConf:SetSize(120, 22)
    btnRestoreConf:SetPoint("TOPRIGHT", -4, -354)
    btnRestoreConf:SetText("Restore .conf")
    btnRestoreConf:SetScript("OnClick", function()
        SendServerCmd(".reload config")
    end)
end

--- TAB 3: Target Inspector & SetRank ---
do
    local tab3 = tabContents[3]

    local tgtHeader = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    tgtHeader:SetPoint("TOPLEFT", 4, -2)
    tgtHeader:SetText("Live Target Scaling Inspector")

    local tgtBox = CreateFrame("Frame", nil, tab3)
    tgtBox:SetPoint("TOPLEFT", 2, -18)
    tgtBox:SetPoint("TOPRIGHT", -2, -18)
    tgtBox:SetHeight(186)
    ApplyBackdrop(tgtBox, 0.72, 0.25, 0.55, 0.75)

    UI.tgtLines = {}
    for i = 1, 10 do
        local fs = tgtBox:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 8, -8 - (i - 1) * 17)
        fs:SetPoint("TOPRIGHT", -8, -8 - (i - 1) * 17)
        fs:SetJustifyH("LEFT")
        UI.tgtLines[i] = fs
    end

    local btnInspectNow = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
    btnInspectNow:SetSize(188, 22)
    btnInspectNow:SetPoint("TOPLEFT", 4, -212)
    btnInspectNow:SetText("Inspect Selected Target")
    btnInspectNow:SetScript("OnClick", function()
        SendServerCmd(".gscaling sync target")
    end)

    local btnChatStatus = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
    btnChatStatus:SetSize(188, 22)
    btnChatStatus:SetPoint("LEFT", btnInspectNow, "RIGHT", 8, 0)
    btnChatStatus:SetText("Print .gscaling status")
    btnChatStatus:SetScript("OnClick", function()
        SendServerCmd(".gscaling status")
    end)

    local rankHeader = tab3:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    rankHeader:SetPoint("TOPLEFT", 4, -246)
    rankHeader:SetText("Live Target Rank Override (.gscaling setrank - Admin)")

    local rankBtnDefs = {
        { label = "Normal (0)",     cmd = "0" },
        { label = "Elite (1)",      cmd = "1" },
        { label = "MiniBoss (2)",   cmd = "2" },
        { label = "Skull Boss (3)", cmd = "3" },
        { label = "Rare (4)",       cmd = "4" },
        { label = "Reset Native",   cmd = "reset" },
    }

    for idx, def in ipairs(rankBtnDefs) do
        local col = (idx - 1) % 3
        local row = math.floor((idx - 1) / 3)
        local b = CreateFrame("Button", nil, tab3, "UIPanelButtonTemplate")
        b:SetSize(124, 22)
        b:SetPoint("TOPLEFT", 4 + col * 130, -264 - row * 26)
        b:SetText(def.label)
        b:SetScript("OnClick", function()
            if not UnitExists("target") or UnitIsPlayer("target") then
                PrintMsg("Select a creature first.")
                return
            end
            SendServerCmd(".gscaling setrank " .. def.cmd)
        end)
    end

    local rankTip = tab3:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    rankTip:SetPoint("TOPLEFT", 4, -324)
    rankTip:SetWidth(382)
    rankTip:SetJustifyH("LEFT")
    rankTip:SetText("Tip: After changing a creature's rank, deselect and re-target it to refresh Blizzard's portrait dragon/skull frame immediately.")
end

--- TAB 4: Dynamic Overworld Rank Promotion ---
do
    local tab4 = tabContents[4]

    local prHeader = tab4:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    prHeader:SetPoint("TOPLEFT", 4, -2)
    prHeader:SetText("Overworld Dynamic Rank Promotion (.gscaling promote)")

    local prBox = CreateFrame("Frame", nil, tab4)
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

    UI.btnPrTrash = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrTrash:SetSize(124, 22)
    UI.btnPrTrash:SetPoint("TOPLEFT", 4, -78)
    UI.btnPrTrash:SetText("Trash>Elite")
    UI.btnPrTrash:SetScript("OnClick", function() SendServerCmd(".gscaling promote trash") end)

    UI.btnPrElite = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrElite:SetSize(124, 22)
    UI.btnPrElite:SetPoint("LEFT", UI.btnPrTrash, "RIGHT", 6, 0)
    UI.btnPrElite:SetText("Elite>Boss")
    UI.btnPrElite:SetScript("OnClick", function() SendServerCmd(".gscaling promote elite") end)

    UI.btnPrCity = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrCity:SetSize(124, 22)
    UI.btnPrCity:SetPoint("LEFT", UI.btnPrElite, "RIGHT", 6, 0)
    UI.btnPrCity:SetText("City NPCs")
    UI.btnPrCity:SetScript("OnClick", function() SendServerCmd(".gscaling promote city") end)

    -- Live Promote Scope Toggles
    UI.btnPrDun = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrDun:SetSize(124, 20)
    UI.btnPrDun:SetPoint("TOPLEFT", 4, -104)
    UI.btnPrDun:SetScript("OnClick", function() SendServerCmd(".gscaling set prdun") end)

    UI.btnPrRaid = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrRaid:SetSize(124, 20)
    UI.btnPrRaid:SetPoint("LEFT", UI.btnPrDun, "RIGHT", 6, 0)
    UI.btnPrRaid:SetScript("OnClick", function() SendServerCmd(".gscaling set prraid") end)

    UI.btnPrBG = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    UI.btnPrBG:SetSize(124, 20)
    UI.btnPrBG:SetPoint("LEFT", UI.btnPrRaid, "RIGHT", 6, 0)
    UI.btnPrBG:SetScript("OnClick", function() SendServerCmd(".gscaling set prbg") end)

    local areaHeader = tab4:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    areaHeader:SetPoint("TOPLEFT", 4, -132)
    areaHeader:SetText("Create Improvised Overworld Dungeon / Raid Area Here")

    local radLabel = tab4:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
    radLabel:SetPoint("TOPLEFT", 6, -154)
    radLabel:SetText("Radius (yd):")

    UI.radBox = CreateNumericBox(tab4, "GSC_PromoteRadiusBox", 48, 4)
    UI.radBox:SetPoint("LEFT", radLabel, "RIGHT", 8, 0)
    UI.radBox:SetText("150")

    local prModes = {
        { key = "both",  label = "Mode: Both (Raid)" },
        { key = "trash", label = "Mode: Trash>Elite" },
        { key = "elite", label = "Mode: Elite>Boss" },
    }
    local prModeIdx = 1

    local btnPrMode = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    btnPrMode:SetSize(184, 22)
    btnPrMode:SetPoint("LEFT", UI.radBox, "RIGHT", 8, 0)
    btnPrMode:SetText(prModes[1].label)
    btnPrMode:SetScript("OnClick", function(self)
        prModeIdx = (prModeIdx % #prModes) + 1
        self:SetText(prModes[prModeIdx].label)
    end)

    local btnPrCreate = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    btnPrCreate:SetSize(188, 22)
    btnPrCreate:SetPoint("TOPLEFT", 4, -180)
    btnPrCreate:SetText("Create Area Here")
    btnPrCreate:SetScript("OnClick", function()
        local r = ParseInputNumber(UI.radBox, 10, 1000, true) or GS.promote.defRadius or 150
        SendServerCmd(string.format(".gscaling promote area %d %s", r, prModes[prModeIdx].key))
    end)

    local btnPrClear = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    btnPrClear:SetSize(188, 22)
    btnPrClear:SetPoint("LEFT", btnPrCreate, "RIGHT", 8, 0)
    btnPrClear:SetText("Clear All & Revert")
    btnPrClear:SetScript("OnClick", function()
        SendServerCmd(".gscaling promote clear")
    end)

    local zonesHeader = tab4:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    zonesHeader:SetPoint("TOPLEFT", 4, -212)
    zonesHeader:SetText("Active Dynamic Promoted Areas")

    local btnPrChatStatus = CreateFrame("Button", nil, tab4, "UIPanelButtonTemplate")
    btnPrChatStatus:SetSize(96, 18)
    btnPrChatStatus:SetPoint("TOPRIGHT", -4, -210)
    btnPrChatStatus:SetText("Chat Status")
    btnPrChatStatus:SetScript("OnClick", function() SendServerCmd(".gscaling promote status") end)

    UI.zoneRows = {}
    for i = 1, 7 do
        local fs = tab4:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        fs:SetPoint("TOPLEFT", 6, -234 - (i - 1) * 18)
        fs:SetPoint("TOPRIGHT", -6, -234 - (i - 1) * 18)
        fs:SetJustifyH("LEFT")
        fs:SetText("")
        UI.zoneRows[i] = fs
    end
end

--- TAB 5: Options ---
do
    local tab5 = tabContents[5]

    local optHeader = tab5:CreateFontString(nil, "OVERLAY", "GameFontNormal")
    optHeader:SetPoint("TOPLEFT", 4, -2)
    optHeader:SetText("Display & Addon Options")

    local function CreateOptCB(yOff, label, dbKey, onToggle)
        local cb = CreateFrame("CheckButton", nil, tab5, "UICheckButtonTemplate")
        cb:SetSize(22, 22)
        cb:SetPoint("TOPLEFT", 2, yOff)
        local txt = cb:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
        txt:SetPoint("LEFT", cb, "RIGHT", 4, 0)
        txt:SetText(label)
        cb.dbKey = dbKey
        cb:SetScript("OnClick", function(self)
            local val = self:GetChecked() and true or false
            if GlobalScalingUIDB then
                GlobalScalingUIDB[dbKey] = val
            end
            if onToggle then
                onToggle(val)
            end
            if UI.blizzPanel and UI.blizzPanel:IsShown() and RefreshBlizzOptionsPanel then
                RefreshBlizzOptionsPanel()
            end
        end)
        return cb
    end

    UI.optCBs = {
        CreateOptCB(-22,  "Show Floating Status HUD", "showHUD", function() RefreshStatusHUD() end),
        CreateOptCB(-44,  "Lock Floating Status HUD position", "lockHUD"),
        CreateOptCB(-66,  "Auto-inspect targeted creatures in real time", "autoTargetSync"),
        CreateOptCB(-88,  "Show scaling hints on creature tooltips", "showUnitTooltip"),
        CreateOptCB(-110, "Show Zone Scaling Banner on dungeon/raid entry", "showEnvBanner"),
        CreateOptCB(-132, "Show Scaled Max-Level Quest Gold toasts", "showQuestToasts"),
        CreateOptCB(-154, "Play subtle sound on notifications", "playSounds"),
        CreateOptCB(-176, "Show Minimap button", "showMinimap", function(val)
            if GSC_MinimapButton then
                if val then GSC_MinimapButton:Show() else GSC_MinimapButton:Hide() end
            end
        end),
    }

    UI.btnDemo = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    UI.btnDemo:SetSize(188, 22)
    UI.btnDemo:SetPoint("TOPLEFT", 4, -210)
    UI.btnDemo:SetText("Preview HUD & Toast")
    UI.btnDemo:SetScript("OnClick", function()
        GS.demoMode = true
        RefreshStatusHUD()
        ShowQuestGoldToast(9999, 132300)
    end)

    UI.btnResetPos = CreateFrame("Button", nil, tab5, "UIPanelButtonTemplate")
    UI.btnResetPos:SetSize(188, 22)
    UI.btnResetPos:SetPoint("LEFT", UI.btnDemo, "RIGHT", 8, 0)
    UI.btnResetPos:SetText("Reset Window Positions")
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

    local optCmdHint = tab5:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
    optCmdHint:SetPoint("TOPLEFT", 4, -244)
    optCmdHint:SetWidth(382)
    optCmdHint:SetJustifyH("LEFT")
    optCmdHint:SetText("Slash commands: /gscale (or /gscaling) | /gscale config | /gscale hud | /gscale target | /gscale promote | /gscale update | /gscale sync | /gscale demo | /gscale minimap\n(Uses /gscale so it never conflicts with GearScore /gs.)")
end

RefreshPanelUI = function()
    if GS.synced then
        UI.panelSyncLabel:SetText("|cff40ff80Synced|r" .. (GS.isAdmin and " |cffffd700(Admin)|r" or ""))
    else
        UI.panelSyncLabel:SetText("|cffffaa00Waiting sync...|r")
    end

    local s = GS.state
    local e = GS.env
    local f = GS.follow
    local p = GS.promote

    -- Tab 1: Overview
    local zone = GetRealZoneText() or ("Map #" .. tostring(e.mapId))
    local diffStr = GetDiffLabel(e.envType, e.diff)
    UI.ovStatusLine:SetText(string.format("Module: %s  |  Dun: %s  |  Raid: %s  |  BG/Arena: %s",
        s.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r",
        s.affDun and "ON" or "OFF", s.affRaid and "ON" or "OFF", s.affBG and "ON" or "OFF"))
    UI.ovZoneLine:SetText(string.format("Zone: |cffffffff%s|r (%s%s) -> |cffffd700Lv %d|r (%s)",
        zone, ENV_LABELS[e.envType] or "World", diffStr ~= "" and (" " .. diffStr) or "",
        e.effBaseLvl, e.isExcluded and "|cffff5555Excluded|r" or e.lvlSource))
    UI.ovLevelsLine:SetText(string.format("Fixed Levels -> OW: |cffffd700%d|r | Dun: |cffffd700%d|r | Raid: |cffffd700%d|r", s.owLvl, s.dunLvl, s.raidLvl))
    UI.ovMultsLine:SetText(string.format("Mults -> Gen: |cff66eeff%.2fx|r | OW: |cff66eeff%.2fx|r | Elem: M %.2f / Wpn %.2f",
        s.multGen, s.multOW, s.elemMelee, s.elemWeapon))
    UI.ovRewardsLine:SetText(string.format("QuestXP: %s (%.2fx, MaxGold: %s)  |  BaseGold: %s (<=%.0fx)",
        s.qXpOn and "|cff40ff80ON|r" or "|cff888888OFF|r", s.qXpMult, s.qXpMaxGold and "ON" or "OFF",
        s.goldOn and "|cff40ff80ON|r" or "|cff888888OFF|r", s.goldMaxR))
    UI.ovVisualLine:SetText(string.format("Portraits: %s  |  SizeOW: %s  |  SizeMaps: %s  |  FriendlySize: %s",
        s.visRank and "ON" or "OFF", e.sizeOW and "ON" or "OFF", e.sizeMap and "ON" or "OFF", e.sizeFriendly and "ON" or "OFF"))

    local fpActiveStr = (f.fpLvl > 0 and f.fpName ~= "")
        and string.format("|cff40ff80%s (Lv %d)|r%s", f.fpName, f.fpLvl, f.fpManual and " [Manual]" or "")
        or (f.fpOn and (f.fpFallback and "|cffffaa00Offline (Fixed)|r" or "|cffff6666Offline (Paused)|r") or "|cff888888OFF|r")
    UI.flNamedLine:SetText("Named Player: " .. fpActiveStr)
    UI.flScopeLine:SetText(string.format("Scope: OW:%s Dun:%s Raid:%s | OnlyAround:%s (%d yd)",
        f.fpOW and "Y" or "N", f.fpDun and "Y" or "N", f.fpRaid and "Y" or "N",
        f.fpOnlyAround and "YES" or "NO", f.fpRadius))

    local ilExtra = (e.instLeaderName ~= "" and e.instLeaderLvl > 0)
        and string.format(" (Here: %s Lv %d)", e.instLeaderName, e.instLeaderLvl) or ""
    UI.flLeaderLine:SetText(string.format("Instance Leader: %s | Dun:%s Raid:%s | Prio:%s%s",
        f.ilOn and "|cff40ff80ON|r" or "|cff888888OFF|r",
        f.ilDun and "Y" or "N", f.ilRaid and "Y" or "N", f.ilPrio and "Leader" or "Named", ilExtra))

    FormatToggleBtn(UI.btnFollowLeader, "Leader", f.ilOn)
    FormatToggleBtn(UI.btnFpOW, "FP OW", f.fpOW)
    FormatToggleBtn(UI.btnFpDun, "FP Dun", f.fpDun)
    FormatToggleBtn(UI.btnFpRaid, "FP Raid", f.fpRaid)
    FormatToggleBtn(UI.btnFpOnlyAround, "Around", f.fpOnlyAround)
    UI.btnFpFallback:SetText(f.fpFallback and "Off: |cff40ff80Fixed|r" or "Off: |cffff8844Pause|r")
    UI.btnIlPrio:SetText(f.ilPrio and "Prio: |cff66eeffLeader|r" or "Prio: |cffffd700Named|r")
    SyncEditBoxText(UI.fpRadBox, tostring(f.fpRadius or 200))

    -- Tab 2: Live Config
    SyncEditBoxText(UI.cfgOwLvlBox,     tostring(s.owLvl or 80))
    SyncEditBoxText(UI.cfgDunLvlBox,    tostring(s.dunLvl or 80))
    SyncEditBoxText(UI.cfgRaidLvlBox,   tostring(s.raidLvl or 80))
    SyncEditBoxText(UI.cfgMultGenBox,   string.format("%.2f", s.multGen or 1.0))
    SyncEditBoxText(UI.cfgMultOWBox,    string.format("%.2f", s.multOW or 1.0))
    SyncEditBoxText(UI.cfgElemMBox,     string.format("%.2f", s.elemMelee or 0.38))
    SyncEditBoxText(UI.cfgElemWBox,     string.format("%.2f", s.elemWeapon or 0.38))
    SyncEditBoxText(UI.cfgQxpMultBox,   string.format("%.2f", s.qXpMult or 1.0))
    SyncEditBoxText(UI.cfgQGoldMultBox, string.format("%.2f", s.qXpGoldMult or 1.0))
    SyncEditBoxText(UI.cfgGoldMaxRBox,  string.format("%.1f", s.goldMaxR or 20.0))

    FormatToggleBtn(UI.btnCfgDun,     "Dungeons", s.affDun)
    FormatToggleBtn(UI.btnCfgRaid,    "Raids",    s.affRaid)
    FormatToggleBtn(UI.btnCfgBG,      "BG/Arena", s.affBG)
    FormatToggleBtn(UI.btnCfgVisRank, "Portr",    s.visRank)
    FormatToggleBtn(UI.btnCfgSizeOW,  "SzOW",     e.sizeOW)
    FormatToggleBtn(UI.btnCfgSizeMap, "SzMap",    e.sizeMap)
    FormatToggleBtn(UI.btnCfgSizeFr,  "Frnd",     e.sizeFriendly)
    FormatToggleBtn(UI.btnCfgQXP,     "QuestXP",  s.qXpOn)
    FormatToggleBtn(UI.btnCfgQMaxG,   "MaxGold",  s.qXpMaxGold)
    FormatToggleBtn(UI.btnCfgQVis,    "QVisual",  s.qXpVis)
    FormatToggleBtn(UI.btnCfgGold,    "BaseGold", s.goldOn)

    -- Tab 3: Target Inspector
    local t = GS.target
    if not t.valid then
        UI.tgtLines[1]:SetText("|cffaaaaaaNo creature currently inspected.|r")
        UI.tgtLines[2]:SetText("|cff888888Target any creature (auto-inspect) or click 'Inspect Selected Target'.|r")
        for i = 3, 10 do UI.tgtLines[i]:SetText("") end
    else
        local flags = {}
        if t.isCustom then table.insert(flags, "|cffffd700[CUSTOM]|r") end
        if t.isElemMelee then table.insert(flags, "|cff66ccff[ELEM MELEE]|r") end
        if t.isExcluded then table.insert(flags, "|cffff4444[EXCLUDED]|r") end
        local flagStr = (#flags > 0) and (" " .. table.concat(flags, " ")) or ""
        UI.tgtLines[1]:SetText(string.format("|cffffffff%s|r%s", t.name, flagStr))
        UI.tgtLines[2]:SetText(string.format("Entry: |cffcccccc%d|r (Diff: %d)  |  Env: |cff99ccff%s|r",
            t.entry, t.diffEntry, ENV_LABELS[t.envType] or "World"))
        UI.tgtLines[3]:SetText(string.format("Level: Native |cffaaaaaa%d|r -> Live |cffffd700%d|r (Bonus: %+d)",
            t.nativeLvl, t.liveLvl, t.lvlBonus))
        UI.tgtLines[4]:SetText(string.format("Rank: %s -> |cff40ff80%s|r",
            GetRankLabel(t.nativeRank, t.envType), GetRankLabel(t.effRank, t.envType)))
        UI.tgtLines[5]:SetText(string.format("Rank Source: |cff66eeff%s|r", t.rankSource))
        UI.tgtLines[6]:SetText(string.format("Config Mults: HP %.2f | Dmg %.2f | Sp %.2f | DoT %.2f | Arm %.2f",
            t.hpMult, t.dmgMult, t.spellMult, t.dotMult, t.armorMult))
        UI.tgtLines[7]:SetText(string.format("Intrinsic: HP %.2fx | Dmg %.2fx | Sp %.2fx | DoT %.2fx",
            t.intHp, t.intDmg, t.intSpell, t.intDoT))
        UI.tgtLines[8]:SetText(string.format("Intrinsic (cont): Heal %.2fx | CoreSpell %.2fx",
            t.intHeal, t.intCoreSp))
        UI.tgtLines[9]:SetText(string.format("Loot Gold Mult: |cffffd700%.2fx|r (Cfg: %.2fx)  |  Scale: %.2f",
            t.effGoldMult, t.cfgGoldMult, t.scale))
        UI.tgtLines[10]:SetText(string.format("Live Stats: HP |cff40ff80%s|r | Armor %s | AP %s",
            FormatNumber(t.maxHp), FormatNumber(t.armor), FormatNumber(t.ap)))
    end

    -- Tab 4: Promote
    UI.prLine1:SetText(string.format("Global Overworld: %s  |  Trash->Elite: %s  |  Elite->Boss: %s",
        p.dynOn and "|cff40ff80ON|r" or "|cff888888OFF|r",
        p.trash and "|cffffd700ON|r" or "OFF",
        p.elite and "|cffff7744ON|r" or "OFF"))
    UI.prLine2:SetText(string.format("City NPCs: %s  |  Dungeons: %s  |  Raids: %s  |  BGs: %s",
        p.city and "YES" or "NO", p.dun and "YES" or "NO", p.raid and "YES" or "NO", p.bg and "YES" or "NO"))
    UI.prLine3:SetText(string.format("Active Dynamic Areas: |cffffd700%d|r  |  Default Radius: %d yd",
        p.zoneCount, p.defRadius))

    FormatToggleBtn(UI.btnPrTrash, "Trash>Elite", p.trash)
    FormatToggleBtn(UI.btnPrElite, "Elite>Boss",  p.elite)
    FormatToggleBtn(UI.btnPrCity,  "City NPCs",   p.city)
    FormatToggleBtn(UI.btnPrDun,   "In Dun",      p.dun)
    FormatToggleBtn(UI.btnPrRaid,  "In Raid",     p.raid)
    FormatToggleBtn(UI.btnPrBG,    "In BG",       p.bg)

    if #p.zones == 0 then
        UI.zoneRows[1]:SetText("|cff888888No active promoted areas. Use 'Create Area Here' above.|r")
        for i = 2, 7 do UI.zoneRows[i]:SetText("") end
    else
        for i = 1, 7 do
            local z = p.zones[i]
            if z then
                local mStr = (z.trash and z.elite) and "Trash+Elite" or (z.trash and "Trash>Elite" or "Elite>Boss")
                local hereTag = (z.mapId == e.mapId) and " |cff40ff80[This Map]|r" or ""
                UI.zoneRows[i]:SetText(string.format("#%d Map %d (%.0f, %.0f) R=%d yd |cffffd700[%s]|r%s",
                    z.idx, z.mapId, z.x, z.y, z.radius, mStr, hereTag))
            else
                UI.zoneRows[i]:SetText("")
            end
        end
    end

    -- Tab 5: Options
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
            func = function()
                GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD
                RefreshStatusHUD()
            end,
        },
        {
            text = "Open Live Config (Levels & Mults)",
            func = function()
                SelectTab(2)
                panel:Show()
            end,
        },
        {
            text = GS.state.enable and "|cffff6666Disable Scaling (.gscaling toggle)|r" or "|cff40ff80Enable Scaling (.gscaling toggle)|r",
            func = function() SendServerCmd(".gscaling toggle") end,
        },
        {
            text = "Update Nearby Creatures (.gscaling update)",
            func = function() SendServerCmd(".gscaling update") end,
        },
        {
            text = "Follow Me (.gscaling follow me)",
            func = function() SendServerCmd(".gscaling follow me") end,
        },
        {
            text = GS.follow.ilOn and "Follow Instance Leader: OFF" or "Follow Instance Leader: ON",
            func = function() SendServerCmd(".gscaling follow leader") end,
        },
        {
            text = "Follow Off (.gscaling follow off)",
            func = function() SendServerCmd(".gscaling follow off") end,
        },
        {
            text = "|cffffaa33Promote Area Here (150yd Both)|r",
            func = function() SendServerCmd(".gscaling promote area 150 both") end,
        },
        {
            text = "Clear All Promotions (.gscaling promote clear)",
            func = function() SendServerCmd(".gscaling promote clear") end,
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
        if GlobalScalingUIDB then
            GlobalScalingUIDB.minimapAngle = angle
        end
        UpdateMinimapPosition()
    end)
end)

minimapBtn:SetScript("OnDragStop", function(self)
    self:SetScript("OnUpdate", nil)
end)

minimapBtn:SetScript("OnClick", function(self, button)
    if button == "RightButton" then
        ToggleDropDownMenu(1, nil, quickDropdown, self, 0, 0)
    else
        if panel:IsShown() then
            panel:Hide()
        else
            RefreshPanelUI()
            SelectTab(activeTab)
            panel:Show()
        end
    end
end)

minimapBtn:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_LEFT")
    GameTooltip:AddLine("|cff33ff99Global Scaling|r")
    GameTooltip:AddLine("Status: " .. (GS.state.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r"), 1, 1, 1)
    GameTooltip:AddLine(string.format("Zone Base Lv: |cffffd700%d|r (%s)  |  Gen %.2fx",
        GS.env.effBaseLvl, GS.env.lvlSource, GS.state.multGen), 0.85, 0.95, 1.0)
    if GS.promote.dynOn or GS.promote.zoneCount > 0 then
        GameTooltip:AddLine(string.format("Promote: |cffffaa33Active (%d area(s))|r", GS.promote.zoneCount), 1, 0.8, 0.3)
    end
    GameTooltip:AddLine(" ")
    GameTooltip:AddLine("|cff00ff00Left-Click:|r Open Control Panel", 0.8, 0.8, 0.8)
    GameTooltip:AddLine("|cff00ff00Right-Click:|r Quick Scaling Menu", 0.8, 0.8, 0.8)
    GameTooltip:Show()
end)

minimapBtn:SetScript("OnLeave", function() GameTooltip:Hide() end)

--------------------------------------------------------------------------------
-- 5. Subtle Creature Tooltip Integration
--------------------------------------------------------------------------------

GameTooltip:HookScript("OnTooltipCleared", function(self)
    self._gscStamped = nil
end)

GameTooltip:HookScript("OnTooltipSetUnit", function(self)
    if self._gscStamped or not GlobalScalingUIDB or not GlobalScalingUIDB.showUnitTooltip or not GS.synced then
        return
    end
    local _, unit = self:GetUnit()
    if not unit or UnitIsPlayer(unit) then
        return
    end

    -- Exact server data when hovering our currently inspected target
    local t = GS.target
    if t.valid and UnitExists("target") and UnitIsUnit(unit, "target") then
        self._gscStamped = true
        if t.isExcluded then
            self:AddLine("|cff33ff99[GS]|r Excluded creature", 0.9, 0.4, 0.4)
        else
            self:AddLine(string.format("|cff33ff99[GS]|r Native Lv %d -> %d | %s [%s]",
                t.nativeLvl, t.liveLvl, GetRankLabel(t.effRank, t.envType), t.rankSource), 0.55, 1.0, 0.75)
            self:AddLine(string.format("  HP %.1fx | Dmg %.1fx | Sp %.1fx | Gold %.1fx",
                t.hpMult * t.intHp, t.dmgMult * t.intDmg, t.spellMult * t.intSpell, t.effGoldMult), 0.80, 0.92, 0.85)
        end
        self:Show()
        return
    end

    -- Compact zone summary for other hostile creatures
    if not UnitCanAttack("player", unit) then
        return
    end
    local e = GS.env
    if GS.state.enable and e.isActiveHere and not e.isExcluded then
        self._gscStamped = true
        local line = string.format("|cff33ff99[GS]|r Scaled Zone: Base Lv %d (%s)", e.effBaseLvl, e.lvlSource)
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
    if panel:IsShown() then
        RefreshPanelUI()
    end
    if UI.blizzPanel and UI.blizzPanel:IsShown() and RefreshBlizzOptionsPanel then
        RefreshBlizzOptionsPanel()
    end
end

local function HandleAddonMessage(msg)
    if not msg or msg == "" then
        return
    end

    local p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16, p17, p18, p19, p20, p21 = strsplit("|", msg)

    if p1 == "STATE" then
        GS.synced            = true
        GS.state.enable      = (tonumber(p2) == 1)
        GS.state.affDun      = (tonumber(p3) == 1)
        GS.state.affRaid     = (tonumber(p4) == 1)
        GS.state.affBG       = (tonumber(p5) == 1)
        GS.state.owLvl       = tonumber(p6) or 80
        GS.state.dunLvl      = tonumber(p7) or 80
        GS.state.raidLvl     = tonumber(p8) or 80
        GS.state.multGen     = tonumber(p9) or 1.0
        GS.state.multOW      = tonumber(p10) or 1.0
        GS.state.elemMelee   = tonumber(p11) or 0.38
        GS.state.elemWeapon  = tonumber(p12) or 0.38
        GS.state.qXpOn       = (tonumber(p13) == 1)
        GS.state.qXpMult     = tonumber(p14) or 1.0
        GS.state.qXpMaxGold  = (tonumber(p15) == 1)
        GS.state.qXpGoldMult = tonumber(p16) or 1.0
        GS.state.qXpVis      = (tonumber(p17) == 1)
        GS.state.goldOn      = (tonumber(p18) == 1)
        GS.state.goldMaxR    = tonumber(p19) or 20.0
        GS.state.visRank     = (tonumber(p20) == 1)
        GS.isAdmin           = (tonumber(p21) == 1)
        RefreshAllViews()

    elseif p1 == "FOLLOW" then
        GS.synced              = true
        GS.follow.fpOn         = (tonumber(p2) == 1)
        GS.follow.fpOW         = (tonumber(p3) == 1)
        GS.follow.fpDun        = (tonumber(p4) == 1)
        GS.follow.fpRaid       = (tonumber(p5) == 1)
        GS.follow.fpOnlyAround = (tonumber(p6) == 1)
        GS.follow.fpRadius     = tonumber(p7) or 200
        GS.follow.fpFallback   = (tonumber(p8) == 1)
        GS.follow.fpManual     = (tonumber(p9) == 1)
        GS.follow.fpLvl        = tonumber(p10) or 0
        GS.follow.fpName       = p11 or ""
        GS.follow.ilOn         = (tonumber(p12) == 1)
        GS.follow.ilDun        = (tonumber(p13) == 1)
        GS.follow.ilRaid       = (tonumber(p14) == 1)
        GS.follow.ilPrio       = (tonumber(p15) == 1)
        RefreshAllViews()

    elseif p1 == "PROMOTE" then
        GS.synced            = true
        GS.promote.dynOn     = (tonumber(p2) == 1)
        GS.promote.trash     = (tonumber(p3) == 1)
        GS.promote.elite     = (tonumber(p4) == 1)
        GS.promote.city      = (tonumber(p5) == 1)
        GS.promote.dun       = (tonumber(p6) == 1)
        GS.promote.raid      = (tonumber(p7) == 1)
        GS.promote.bg        = (tonumber(p8) == 1)
        GS.promote.defRadius = tonumber(p9) or 150
        GS.promote.zoneCount = tonumber(p10) or 0
        RefreshAllViews()

    elseif p1 == "ZONES" and p2 == "CLEAR" then
        GS.promote.zones = {}
        RefreshAllViews()

    elseif p1 == "ZONE" then
        table.insert(GS.promote.zones, {
            idx    = tonumber(p2) or (#GS.promote.zones + 1),
            mapId  = tonumber(p3) or 0,
            x      = tonumber(p4) or 0,
            y      = tonumber(p5) or 0,
            radius = tonumber(p6) or 150,
            trash  = (tonumber(p7) == 1),
            elite  = (tonumber(p8) == 1),
        })
        RefreshAllViews()

    elseif p1 == "ENV" then
        GS.synced              = true
        local newMapId         = tonumber(p2) or 0
        GS.env.mapId           = newMapId
        GS.env.diff            = tonumber(p3) or 0
        GS.env.envType         = tonumber(p4) or 0
        GS.env.isExcluded      = (tonumber(p5) == 1)
        GS.env.isActiveHere    = (tonumber(p6) == 1)
        GS.env.effBaseLvl      = tonumber(p7) or 80
        GS.env.lvlSource       = p8 or "Fixed"
        GS.env.instLeaderName  = p9 or ""
        GS.env.instLeaderLvl   = tonumber(p10) or 0
        GS.env.sizeOW          = (tonumber(p11) == 1)
        GS.env.sizeMap         = (tonumber(p12) == 1)
        GS.env.sizeFriendly    = (tonumber(p13) == 1)

        if newMapId ~= GS.lastBannerMapId then
            GS.lastBannerMapId = newMapId
            if GS.env.envType == 1 or GS.env.envType == 2 then
                ShowEnvBanner()
            end
        end
        RefreshAllViews()

    elseif p1 == "TARGET" and p2 == "NONE" then
        GS.target.valid = false
        RefreshAllViews()

    elseif p1 == "TGT1" then
        GS.target.valid       = true
        GS.target.guidRaw     = p2 or ""
        GS.target.entry       = tonumber(p3) or 0
        GS.target.diffEntry   = tonumber(p4) or 0
        GS.target.envType     = tonumber(p5) or 0
        GS.target.isCustom    = (tonumber(p6) == 1)
        GS.target.isElemMelee = (tonumber(p7) == 1)
        GS.target.isExcluded  = (tonumber(p8) == 1)
        GS.target.nativeRank  = tonumber(p9) or 0
        GS.target.effRank     = tonumber(p10) or 0
        GS.target.nativeLvl   = tonumber(p11) or 0
        GS.target.liveLvl     = tonumber(p12) or 0
        GS.target.lvlBonus    = tonumber(p13) or 0
        GS.target.rankSource  = p14 or "Native"
        GS.target.name        = p15 or "Unknown"
        RefreshAllViews()

    elseif p1 == "TGT2" then
        GS.target.hpMult      = tonumber(p2) or 1.0
        GS.target.dmgMult     = tonumber(p3) or 1.0
        GS.target.spellMult   = tonumber(p4) or 1.0
        GS.target.dotMult     = tonumber(p5) or 1.0
        GS.target.armorMult   = tonumber(p6) or 1.0
        GS.target.intHp       = tonumber(p7) or 1.0
        GS.target.intDmg      = tonumber(p8) or 1.0
        GS.target.intSpell    = tonumber(p9) or 1.0
        GS.target.intDoT      = tonumber(p10) or 1.0
        GS.target.intHeal     = tonumber(p11) or 1.0
        GS.target.intCoreSp   = tonumber(p12) or 1.0
        GS.target.effGoldMult = tonumber(p13) or 1.0
        GS.target.cfgGoldMult = tonumber(p14) or 1.0
        GS.target.scale       = tonumber(p15) or 1.0
        GS.target.maxHp       = tonumber(p16) or 0
        GS.target.armor       = tonumber(p17) or 0
        GS.target.ap          = tonumber(p18) or 0
        RefreshAllViews()

    elseif p1 == "QGOLD" then
        ShowQuestGoldToast(tonumber(p2) or 0, tonumber(p3) or 0)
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
    if type(GlobalScalingUIDB) ~= "table" then
        GlobalScalingUIDB = {}
    end
    for k, v in pairs(DEFAULT_DB) do
        if GlobalScalingUIDB[k] == nil then
            GlobalScalingUIDB[k] = v
        end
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
    if GlobalScalingUIDB.showMinimap then
        minimapBtn:Show()
    else
        minimapBtn:Hide()
    end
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
        if rem <= 0 then
            envBanner:Hide()
        elseif rem < 1.0 then
            envBanner:SetAlpha(rem)
        end
    end

    if questToast:IsShown() and questToast.hideAt > 0 then
        local rem = questToast.hideAt - now
        if rem <= 0 then
            questToast:Hide()
        elseif rem < 1.0 then
            questToast:SetAlpha(rem)
        end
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
    bpTitle:SetText("|cff33ff99Global Scaling UI|r  |cff888888v2.2.0|r")

    local bpSub = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall")
    bpSub:SetPoint("TOPLEFT", bpTitle, "BOTTOMLEFT", 0, -6)
    bpSub:SetWidth(355)
    bpSub:SetJustifyH("LEFT")
    bpSub:SetText("Companion UI for mod-global-scaling: live RAM config tuning (levels, multipliers, toggles), HUD, FollowPlayer & Instance Leader controls, Dynamic Rank Promotion builder, and Target Inspector.")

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
        if InterfaceOptionsFrame and InterfaceOptionsFrame:IsShown() then
            InterfaceOptionsFrame:Hide()
        end
        RefreshPanelUI()
        SelectTab(activeTab)
        panel:Show()
    end)

    local bpSyncBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpSyncBtn:SetSize(145, 22)
    bpSyncBtn:SetPoint("LEFT", bpOpenBtn, "RIGHT", 8, 0)
    bpSyncBtn:SetText("Resync (.gscaling)")
    bpSyncBtn:SetScript("OnClick", function()
        SendServerCmd(".gscaling sync")
        PrintMsg("Requested fresh sync from server.")
    end)

    local bpOptHeader = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontNormal")
    bpOptHeader:SetPoint("TOPLEFT", bpOpenBtn, "BOTTOMLEFT", 0, -14)
    bpOptHeader:SetText("Display & Addon Options")

    UI.bpCheckboxes = {}
    local bpCheckboxDefs = {
        { label = "Show Floating Status HUD",                        dbKey = "showHUD", isHUD = true },
        { label = "Lock Floating Status HUD position",               dbKey = "lockHUD" },
        { label = "Auto-inspect targeted creatures in real time",    dbKey = "autoTargetSync" },
        { label = "Show scaling hints on creature tooltips",         dbKey = "showUnitTooltip" },
        { label = "Show Zone Scaling Banner on dungeon/raid entry",  dbKey = "showEnvBanner" },
        { label = "Show Scaled Max-Level Quest Gold toasts",         dbKey = "showQuestToasts" },
        { label = "Play subtle sound on notifications",              dbKey = "playSounds" },
        { label = "Show Minimap button",                             dbKey = "showMinimap", isMinimap = true },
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
            if GlobalScalingUIDB then
                GlobalScalingUIDB[def.dbKey] = val
            end
            if def.isMinimap and GSC_MinimapButton then
                if val then GSC_MinimapButton:Show() else GSC_MinimapButton:Hide() end
            end
            if def.isHUD then
                RefreshStatusHUD()
            end
            if panel:IsShown() then
                RefreshPanelUI()
            end
        end)
        UI.bpCheckboxes[idx] = cb
    end

    local bpDemoBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpDemoBtn:SetSize(165, 22)
    bpDemoBtn:SetPoint("TOPLEFT", bpOptHeader, "BOTTOMLEFT", 0, -178)
    bpDemoBtn:SetText("Preview HUD & Toast")
    bpDemoBtn:SetScript("OnClick", function()
        UI.btnDemo:Click()
    end)

    local bpResetBtn = CreateFrame("Button", nil, blizzPanel, "UIPanelButtonTemplate")
    bpResetBtn:SetSize(170, 22)
    bpResetBtn:SetPoint("LEFT", bpDemoBtn, "RIGHT", 8, 0)
    bpResetBtn:SetText("Reset Window Positions")
    bpResetBtn:SetScript("OnClick", function()
        UI.btnResetPos:Click()
    end)

    local bpCmdNote = blizzPanel:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall")
    bpCmdNote:SetPoint("TOPLEFT", bpDemoBtn, "BOTTOMLEFT", 0, -10)
    bpCmdNote:SetWidth(355)
    bpCmdNote:SetJustifyH("LEFT")
    bpCmdNote:SetText("Slash commands: /gscale | /gscale config | /gscale hud | /gscale target | /gscale promote | /gscale update | /gscale sync | /gscale demo | /gscale minimap")

    RefreshBlizzOptionsPanel = function()
        local syncStr = GS.synced and "|cff40ff80Synced|r" or "|cffffaa00Waiting sync...|r"
        local modStr  = GS.state.enable and "|cff40ff80ENABLED|r" or "|cffff4444DISABLED|r"
        UI.bpStatus:SetText(string.format("Server: %s   |   Module: %s\nZone Base Lv: |cffffd700%d|r (%s)   |   Gen Mult: %.2fx   |   Areas: %d",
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

    if cmd == "" or cmd == "ui" then
        if panel:IsShown() then
            panel:Hide()
        else
            RefreshPanelUI()
            SelectTab(activeTab)
            panel:Show()
        end
    elseif cmd == "config" or cmd == "tune" or cmd == "set" then
        SelectTab(2)
        panel:Show()
    elseif cmd == "hud" then
        GlobalScalingUIDB.showHUD = not GlobalScalingUIDB.showHUD
        RefreshStatusHUD()
        PrintMsg("Floating HUD " .. (GlobalScalingUIDB.showHUD and "shown." or "hidden."))
    elseif cmd == "target" or cmd == "inspect" then
        SendServerCmd(".gscaling sync target")
        SelectTab(3)
        panel:Show()
    elseif cmd == "promote" then
        SelectTab(4)
        panel:Show()
    elseif cmd == "update" then
        SendServerCmd(".gscaling update")
    elseif cmd == "sync" then
        SendServerCmd(".gscaling sync")
        PrintMsg("Sync requested.")
    elseif cmd == "demo" then
        UI.btnDemo:Click()
        PrintMsg("Demo HUD and Quest Gold Toast displayed.")
    elseif cmd == "minimap" then
        GlobalScalingUIDB.showMinimap = not GlobalScalingUIDB.showMinimap
        if GlobalScalingUIDB.showMinimap then minimapBtn:Show() else minimapBtn:Hide() end
        PrintMsg("Minimap button " .. (GlobalScalingUIDB.showMinimap and "shown." or "hidden."))
    else
        PrintMsg("Commands: /gscale | /gscale config | /gscale hud | /gscale target | /gscale promote | /gscale update | /gscale sync | /gscale demo | /gscale minimap")
    end
end
