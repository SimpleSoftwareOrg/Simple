playbook desk_local_form 1 1280 800
host form.test.example
precond session_alive
precond console_unlocked
landmark session_home
control title_input 240,180,640,40 45151c46a91aa47a0f82a461521528ff0cd217df1306d31be44289182f685615:5:5 locate_control Title
control date_input 240,260,320,40 none none Date
control body_input 240,340,640,160 none none Description
control submit_btn 920,660,160,44 none none Publish
screen session_home
check session_home model 0,0,1280,800 session_alive
screen signed_in_home
check signed_in_home hash 0,0,16,16 4462e8c454d303cc4d599629c2fb15dd678f11936d4ef83488a6fb8756eb2f1c
check signed_in_home model 0,0,1280,800 session_alive
screen title_focused
check title_focused hash 220,160,16,16 2d4013f3c9bee01cffa39cc29f5795634e9df9ecc1cb2fc1e04ffbb7b609bde7
check title_focused crop 220,160,16,16 2d4013f3c9bee01cffa39cc29f5795634e9df9ecc1cb2fc1e04ffbb7b609bde7 5 5
check title_focused model 220,160,680,80 no_blocker
screen title_filled
check title_filled hash 0,0,16,16 86fd25080ce245deb77a2dd2da36a6973d32e9628a3b318c2c8d6ca7dfb8b960
check title_filled model 220,160,680,80 screen_matches
screen date_focused
check date_focused hash 0,0,16,16 2586fb05c304c2750318b1a4b296a589dded7e5cdd3af7eb0cd9754156d009d5
check date_focused model 220,240,360,80 screen_matches
screen date_filled
check date_filled hash 0,0,16,16 ac4703f3367d7ace9b006edad17af9ed0a229c443c2f2580f5e5cad30eca269a
check date_filled model 220,240,360,80 screen_matches
screen body_focused
check body_focused hash 0,0,16,16 cf709cd6a3b7f0a54aebfdec265c84e5e0ac308932eb0c0b80786ab046ceeb5f
check body_focused model 220,320,680,200 screen_matches
screen body_filled
check body_filled hash 0,0,16,16 ee5e033c654e0429c3948ed381ec043bce9d05511141ebbc83cb25777279cd6e
check body_filled model 220,320,680,200 screen_matches
screen preview_shown
check preview_shown hash 0,0,16,16 8011afa266a72530f37fd0c81294cac456ed30ed6c331a3978b67d9917efb975
check preview_shown model 160,120,960,520 screen_matches
screen post_published
check post_published hash 0,0,16,16 84ef11082797420bd94172754081c0d4eb39b9cbcaa8a4c6b9f672273da23811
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
