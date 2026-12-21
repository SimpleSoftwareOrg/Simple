playbook desk_test_form 1 1280 800
host form.test.example
precond session_alive
precond console_unlocked
landmark signed_in_home
control title_input 240,180,640,40 none none Title
control date_input 240,260,320,40 none none Date
control body_input 240,340,640,160 none none Description
control submit_btn 920,660,160,44 none none Publish
screen signed_in_home
check signed_in_home model 0,0,1280,800 session_alive
screen title_focused
check title_focused model 220,160,680,80 screen_matches
screen title_filled
check title_filled model 220,160,680,80 screen_matches
screen date_focused
check date_focused model 220,240,360,80 screen_matches
screen date_filled
check date_filled model 220,240,360,80 screen_matches
screen body_focused
check body_focused model 220,320,680,200 screen_matches
screen body_filled
check body_filled model 220,320,680,200 screen_matches
screen preview_shown
check preview_shown model 160,120,960,520 screen_matches
screen post_published
check post_published model 160,120,960,480 screen_matches
step 1 wait signed_in_home signed_in_home 13000
step 2 move title_input signed_in_home 13000
step 3 click title_input title_focused 13000
step 4 type title title_filled 13000
step 5 move date_input title_filled 13000
step 6 click date_input date_focused 13000
step 7 type event_date date_filled 13000
step 8 move body_input date_filled 13000
step 9 click body_input body_focused 13000
step 10 type body_text body_filled 13000
step 11 move submit_btn preview_shown 13000
step 12 click submit_btn post_published 13000
preview 160,120,960,520 preview_matches title,event_date,body_text
gate 12 submit_btn submit_ready
readback post_published readback_outcome 15000
