-- Collision sampling and independent, non-collectible mound presentation.
-- BEGIN GENERATED LOCALIZATION
local TEXT = {
    BURIED_BONE = "Buried bone"
}
-- END GENERATED LOCALIZATION

local frame, bridge, hasError = 0, false, nil
-- A mismatched DLL/Lua pair cannot negotiate this protocol.
local MAGIC, PROTOCOL = 0x465434, 2
local function rpc(op,...) return GameGetFlag(201,MAGIC,op,...) end
local mounds, root = {}, nil
local serial, handshakeMisses = 0, 0
local missingLogged, checkedAPI = false, false
local function owned(m)
    return m.id and BaseIsExist(m.id)
end
local function reset()
    -- Native map ownership tears down children when the map is destroyed.
    bridge=false; hasError=nil; mounds={}; root=nil
    handshakeMisses=0; missingLogged=false; checkedAPI=false
end
canopy.on("title",reset)
canopy.on("save_loaded",reset)
local function verify_api()
    -- Optional animation controls retain the original fallback behavior.
    local required={
        GameGetFlag, GameGetMainGameMapInfo, PlayerGetObject,
        MapGetObject, BaseIsExist, BaseDelete, ObjectDeleteTrace,
        PlayerGetFrontLandID, MapGetLandPos, AnimeCreate_MapDrawAnimeObject,
        ObjectAddTraceAndChild, ObjectSetPos, ObjectSetVisible,
        PlayerIsInteractionCommand, MapIsIndoor, MapGetAreaID, MapIsCollisionArea
    }
    -- Use a fixed bound so a nil entry cannot truncate the check.
    for i=1,17 do
        if type(required[i])~="function" then error("Fast Travel native Lua API unavailable") end
    end
end
local function remove(m)
    if owned(m) then
        if m.attached and root and BaseIsExist(root) then ObjectDeleteTrace(root,m.id) end
        BaseDelete(m.id)
    end
end
local function configure(m)
    if m.configured or (m.lastTry and frame-m.lastTry<15) then return end
    m.lastTry=frame
    if type(AnimeIsExistSeq)~="function" then m.configured=true;return end
    local sequence=AnimeIsExistSeq(m.id,110) and 110 or nil
    if sequence~=nil then
        if sequence~=0 then
            AnimeSetSeq(m.id,sequence,true)
        end
        if type(AnimeSetFrame)=="function" then AnimeSetFrame(m.id,0) end
        if type(AnimeSetSpeed)=="function" then AnimeSetSpeed(m.id,0) end
        m.configured=true
    end
end
local function update_mounds(map,player,front)
    local current=MapGetObject(map)
    if not current or current==0 then return false end
    if root~=current then
        -- Only delete IDs still registered under the same native root.
        mounds={}; root=current
    end
    local visible={}
    for i=0,4 do
        local land=rpc(4,i)
        if not land or land==0 then break end
        -- Reuse the native visibility decision within this frame only.
        if rpc(5,land)==1 then visible[land]=true end
    end
    for land,m in pairs(mounds) do
        if not visible[land] then
            remove(m); mounds[land]=nil
        elseif m.id and not owned(m) then mounds[land]=nil end
    end
    for land in pairs(visible) do
        local m=mounds[land]
        local pos
        -- Native land position is needed only for creation or interaction.
        if not m or land==front then pos=MapGetLandPos(land) end
        if not m and type(pos)=="table" then
            serial=serial+1
            local name="fastTravelMound"..serial
            local id=AnimeCreate_MapDrawAnimeObject(map,name,21,1100,110,true)
            if id and id~=0 then
                m={id=id,name=name,attached=true};mounds[land]=m
                ObjectAddTraceAndChild(root,id)
                ObjectSetPos(id,{x=pos.x,y=pos.y,z=pos.z or 0})
            end
        end
        if m and owned(m) then
            -- Preserve the validated per-frame native visibility behavior.
            ObjectSetVisible(m.id,true)
            local ok,err=pcall(configure,m)
            if not ok and not m.configError then m.configError=true;canopy.log("Fast Travel mound error",tostring(err)) end
            if land==front and type(pos)=="table" and rpc(6,land,m.id)==1 then
                if PlayerIsInteractionCommand(m.id,{x=pos.x,y=pos.y,z=pos.z or 0},60,1153,{commandName=TEXT.BURIED_BONE}) then
                    rpc(7,land,m.id)
                end
            end
        end
    end
    return true
end
local function update_frame()
    if not bridge then
        if frame%4~=0 then return false end
        if not checkedAPI then verify_api();checkedAPI=true end
        bridge=rpc(0,PROTOCOL)==MAGIC
        if not bridge then
            handshakeMisses=handshakeMisses+1
            if handshakeMisses>=30 and not missingLogged then
                missingLogged=true
                canopy.log("Fast Travel DLL missing, disabled, or incompatible. Check installation.")
            end
            return false
        end
        handshakeMisses=0;missingLogged=false
    end
    local mode=rpc(1)
    local field=rpc(3)==1
    -- Reconcile visual deletion even when no points remain.
    if field or next(mounds) or mode~=0 then
        local map=GameGetMainGameMapInfo()
        local player=PlayerGetObject()
        if not map or map==0 or not player or player==0 then return false end
        local sample=mode==2 or (mode==1 and frame%4==0)
        local front
        if field or sample then front=PlayerGetFrontLandID(player) end
        if field then
            if not update_mounds(map,player,front) then return false end
        elseif rpc(4,0)==0 then
            for land,m in pairs(mounds) do remove(m);mounds[land]=nil end
        end
        if sample and front and front~=0 then
            local pos=MapGetLandPos(front)
            if type(pos)=="table" then
                local indoor=MapIsIndoor(MapGetAreaID(map,pos))
                local blocked=MapIsCollisionArea(map,pos,player)
                if type(indoor)=="boolean" and type(blocked)=="boolean" then
                    rpc(2,math.floor(front),blocked and 1 or 0,indoor and 1 or 0)
                end
            end
        end
    end
    -- End-of-frame acknowledgement; errors invalidate it immediately.
    -- Four-frame cadence keeps the idle overhead low, below the native
    -- twelve-frame expiry. No acknowledgement is sent on a failed update.
    if frame%4==0 and rpc(8,PROTOCOL)~=1 then bridge=false;return false end
    return true
end
canopy.on("frame",function()
    frame=frame+1
    if not canopy.in_game() then return end
    local ok,completed=pcall(update_frame)
    if not ok then
        if bridge then pcall(rpc,9,PROTOCOL) end
        bridge=false;checkedAPI=false
        if tostring(completed)~=hasError then canopy.log("Fast Travel bridge error",tostring(completed));hasError=tostring(completed) end
    elseif completed then
        hasError=nil
    end
end)
