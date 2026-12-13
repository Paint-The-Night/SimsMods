; 32-bit Steam Legacy Collection, build 17905164.
; The launcher substitutes relocated addresses. Engine routines use thiscall.

map_click:
    ; Original map handler has already validated that this is a residential lot.
    ; ESI is the neighborhood window, EDI the lot record, EBX the lot number.
    add esp, 8                     ; discard return address and original dialog's first argument
    push ebx
    push dword ptr [edi + 0x14]    ; resident family ID
    push dword ptr [esi + 0x204]   ; selected Family Bin ID
    call merge_with_confirmation
    add esp, 12
    test eax, eax
    jnz map_click_end
    push 0
    mov ecx, esi
    call _set_neighborhood_mode
    push ebx
    call open_house_and_arrive
    add esp, 4
    test eax, eax
    jz map_lot_open
    push 0
    push 0
    push _arrival_error_body
    push _confirm_title
    mov ecx, dword ptr [_dialogs]
    call _show_dialog
    mov eax, dword ptr [_game]
    mov eax, dword ptr [eax + 0x24]
    cmp dword ptr [eax + 0x164], ebx
    jne map_click_end
map_lot_open:
    mov ecx, dword ptr [_game_events]
    push ebx
    push esi
    push 0x10
    call _send_game_event
map_click_end:
    jmp _map_click_cleanup

; Open the merged household using the normal map-to-lot transition.
; Return 4 if the game cannot load, populate or save the destination lot.
open_house_and_arrive:
    push ebp
    mov ebp, esp
    push ebx
    push esi
    push edi
    mov ecx, dword ptr [_dialogs]
    push -1
    push dword ptr [ebp + 8]
    call _load_lot
    mov eax, dword ptr [_game]
    mov ebx, dword ptr [eax + 0x24]
    mov ecx, dword ptr [ebp + 8]
    cmp dword ptr [ebx + 0x164], ecx
    jne arrival_failed
    mov eax, dword ptr [eax]
    test eax, eax
    jz arrival_failed
    mov esi, dword ptr [eax + 0x10]
    mov edi, dword ptr [eax + 0x14]
    test esi, esi
    jz arrival_failed
    test edi, edi
    jz arrival_failed
    cmp dword ptr [esi + 0x110], ecx
    jne arrival_failed
    push edi
    call visit_generator_arrival
    add esp, 4
    test eax, eax
    jnz arrival_failed
    mov esi, dword ptr [esi + 0x12c]
    mov eax, dword ptr [_game]
    mov eax, dword ptr [eax]
    mov eax, dword ptr [eax + 0x10]
    cmp esi, dword ptr [eax + 0x130]
    jae arrival_failed
check_resident:
    push dword ptr [esi]
    mov ecx, edi
    call _find_object_by_member_guid
    test eax, eax
    jz arrival_failed
    add esi, 4
    mov eax, dword ptr [_game]
    mov eax, dword ptr [eax]
    mov eax, dword ptr [eax + 0x10]
    cmp esi, dword ptr [eax + 0x130]
    jb check_resident
    mov ecx, ebx
    call _save_active_house
    test eax, eax
    jne arrival_failed
    jmp arrival_done
arrival_failed:
    mov eax, 4
arrival_done:
    pop edi
    pop esi
    pop ebx
    leave
    ret

; Run only VisitGenerator's stock "reset lot" tree, which spawns absent
; residents. The global reset would also reset unrelated lot objects.
visit_generator_arrival:
    push ebp
    mov ebp, esp
    sub esp, 80
    push esi
    push edi
    mov ecx, dword ptr [ebp + 8]
    push 0xe25246d2
    call _find_lot_object
    test eax, eax
    jz tree_missing
    mov esi, eax
    mov eax, dword ptr [esi + 0x120]
    mov edi, dword ptr [eax + 0xc]
    lea eax, [ebp - 68]
    push 64
    push 0
    push eax
    lea ecx, [ebp - 80]
    call _init_engine_string
    mov dword ptr [ebp - 80], _local_string_vtable
    push -1
    push _arrival_tree
    lea ecx, [ebp - 80]
    call _engine_string_append
    lea eax, [ebp - 80]
    push eax
    mov ecx, edi
    call _find_object_tree
    test ax, ax
    jz tree_missing
    movzx eax, ax
    mov dword ptr [ebp - 8], 0
    mov dword ptr [ebp - 4], 0
    lea ecx, [ebp - 8]
    push ecx
    push eax
    push 0
    push edi
    mov ecx, esi
    call _run_object_tree
    xor eax, eax
    jmp tree_done
tree_missing:
    mov eax, 1
tree_done:
    pop edi
    pop esi
    leave
    ret

merge_with_confirmation:
    push ebp
    mov ebp, esp
    push 1
    push dword ptr [ebp + 16]
    push dword ptr [ebp + 12]
    push dword ptr [ebp + 8]
    call merge_families
    leave
    ret

; merge_families(source ID, destination ID, lot number, show confirmation)
; Return 0 on commit, 1 on rejection, 2 on cancellation, 3 on save failure.
merge_families:
    push ebp
    mov ebp, esp
    sub esp, 52
    push ebx
    push esi
    push edi
    ; Locals -4 source, -8 destination, -12 member count, -16 changed count.
    ; The eight member pointers occupy -52 through -24.
    mov eax, dword ptr [_game]
    test eax, eax
    jz rejected
    mov ebx, dword ptr [eax + 0x24]
    test ebx, ebx
    jz rejected
    cmp dword ptr [ebx + 0x164], 0
    jne rejected
    mov eax, dword ptr [ebp + 8]
    lea ecx, [eax - 1]
    cmp ecx, 1998
    ja rejected
    mov edx, dword ptr [ebp + 12]
    lea ecx, [edx - 1]
    cmp ecx, 1998
    ja rejected
    cmp eax, edx
    je rejected
    push eax
    mov ecx, ebx
    call _find_family
    test eax, eax
    jz rejected
    cmp dword ptr [eax + 0x110], 0
    jne rejected
    cmp dword ptr [eax + 0x13c], 0
    jne rejected
    mov dword ptr [ebp - 4], eax
    mov esi, dword ptr [eax + 0x12c]
    mov edi, dword ptr [eax + 0x130]
    sub edi, esi
    shr edi, 2
    lea eax, [edi - 1]
    cmp eax, 7
    ja rejected
    mov dword ptr [ebp - 12], edi
    push dword ptr [ebp + 12]
    mov ecx, ebx
    call _find_family
    test eax, eax
    jz rejected
    mov ecx, dword ptr [ebp + 16]
    test ecx, ecx
    jle rejected
    cmp dword ptr [eax + 0x110], ecx
    jne rejected
    cmp dword ptr [eax + 0x13c], 0
    jne rejected
    mov ecx, dword ptr [eax + 0x130]
    sub ecx, dword ptr [eax + 0x12c]
    shr ecx, 2
    test ecx, ecx
    jz rejected
    add ecx, edi
    cmp ecx, 8
    ja rejected
    mov dword ptr [ebp - 8], eax
    xor edi, edi
preflight_member:
    push dword ptr [esi + edi*4]
    mov ecx, ebx
    call _find_neighbor_by_guid
    test eax, eax
    jz rejected
    mov cx, word ptr [ebp + 8]
    cmp word ptr [eax + 0xee], cx
    jne rejected
    mov dword ptr [ebp + edi*4 - 52], eax
    inc edi
    cmp edi, dword ptr [ebp - 12]
    jb preflight_member
    cmp dword ptr [ebp + 20], 0
    je begin_transfer
    push 0
    push 2
    push _confirm_body
    push _confirm_title
    mov ecx, dword ptr [_dialogs]
    call _show_dialog
    cmp eax, 4
    jne cancelled
begin_transfer:
    mov dword ptr [ebp - 16], 0
    xor edi, edi
move_member:
    mov esi, dword ptr [ebp + edi*4 - 52]
    push esi
    mov ecx, ebx
    call _remove_family_member
    test eax, eax
    jnz rollback
    inc dword ptr [ebp - 16]
    push dword ptr [ebp - 8]
    push esi
    mov ecx, ebx
    call _add_family_member
    test eax, eax
    jnz rollback
    inc edi
    cmp edi, dword ptr [ebp - 12]
    jb move_member
    call save
    test eax, eax
    jne rollback
    xor eax, eax
    jmp done
rollback:
    mov edi, dword ptr [ebp - 16]
    test edi, edi
    jz save_failed
undo_member:
    dec edi
    mov esi, dword ptr [ebp + edi*4 - 52]
    cmp word ptr [esi + 0xee], 0
    je restore_member
    push esi
    mov ecx, ebx
    call _remove_family_member
    test eax, eax
    jnz save_failed
restore_member:
    push dword ptr [ebp - 4]
    push esi
    mov ecx, ebx
    call _add_family_member
    test eax, eax
    jnz save_failed
    test edi, edi
    jnz undo_member
    call save
save_failed:
    cmp dword ptr [ebp + 20], 0
    je save_failure_result
    push 0
    push 0
    push _error_body
    push _confirm_title
    mov ecx, dword ptr [_dialogs]
    call _show_dialog
save_failure_result:
    mov eax, 3
    jmp done
rejected:
    cmp dword ptr [ebp + 20], 0
    je rejection_result
    push 0
    push 0
    push _reject_body
    push _confirm_title
    mov ecx, dword ptr [_dialogs]
    call _show_dialog
rejection_result:
    mov eax, 1
    jmp done
cancelled:
    mov eax, 2
done:
    pop edi
    pop esi
    pop ebx
    leave
    ret

save:
    mov eax, dword ptr [_game]
    push dword ptr [eax + 0x48]
    mov ecx, ebx
    call _save_neighborhood
    ret
