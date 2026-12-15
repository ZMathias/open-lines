<?xml version="1.0" ?>
<!DOCTYPE fscript SYSTEM "finity.dtd"> 
<fscript>

<!--resource script for Arcade Lines-->
<!--Blue Star Set 3-->
<stringmap>

<!-- Maximale Anzahl der Vorschaubälle-->
<string key="max_preview_size" value="8" />
   
<!-- anzahl der verschiedenen groessen dieses grafiksets-->
    <string key="nr_of_size_sets" value="3"/>

<!-- Groesse des Spielbrettes -->
    <string key="set3_background_sizex" value="1273"/>
    <string key="set3_background_sizey" value="890"/>
    <string key="set2_background_sizex" value="913"/>
    <string key="set2_background_sizey" value="638"/>
    <string key="set1_background_sizex" value="578"/>
    <string key="set1_background_sizey" value="404"/>

<!-- Spielsteine: Groesse der einzelnen Spielsteine -->    
    <string key="set3_size" value="80"/>

 
<!-- Spielsteine: Offsets von der Ballmitte aus gesehen, die ein Spezialeffekt am Ball (z.b. Glitzereffekt) hat-->
    <string key="set3_ballsfx1offsetx" value="-7"/>
    <string key="set3_ballsfx1offsety" value="-7"/>    

<!-- Spielfeldposition -->
    <string key="set3_boardx" value="333"/>
    <string key="set3_boardy" value="116"/>

<!-- Vorschau: Position der Baelle -->
    <string key="set3_previewx" value="1165"/>
    <string key="set3_previewy" value="195"/>


    <string key="set3_previewgap" value="10"/>


<!-- Vorschau: Position der Beschriftung-->
    <string key="set3_previewcaption0x" value="1107"/>
    <string key="set3_previewcaption0y" value="35"/>    
    <string key="set3_previewcaption2000x" value="1093"/>
    <string key="set3_previewcaption2000y" value="40"/>   
   


<!-- Punkteanzeige: Position der Zahlen -->
    <string key="set3_scorex" value="162"/>
    <string key="set3_scorey" value="310"/>



<!-- Punkteanzeige: Postion der Beschriftung -->
    <string key="set3_scorecaption0x" value="78"/>
    <string key="set3_scorecaption0y" value="198"/>    
    <string key="set3_scorecaption2000x" value="59"/>
    <string key="set3_scorecaption2000y" value="201"/>    
        


<!-- Zeitanzeige: Position der Zahlen-->
    <string key="set3_timex" value="161"/>
    <string key="set3_timey" value="480"/> 

    
<!-- Zeitanzeige: Position der Beschriftung-->  
    <string key="set3_timecaption0x" value="28"/>
    <string key="set3_timecaption0y" value="367"/>    
    <string key="set3_timecaption2000x" value="103"/>
    <string key="set3_timecaption2000y" value="368"/>  


 
<!-- Zeitanzeige: Position fuer den Bewellrand -->
    
    <string key="set3_timebewellx" value="25"/>
    <string key="set3_timebewelly" value="430"/> 

<!-- Undo -->
    <string key="set3_undocaption0x" value="80"/>
    <string key="set3_undocaption0y" value="669"/>    
    <string key="set3_undocaption2000x" value="75"/>
    <string key="set3_undocaption2000y" value="665"/>    
    <string key="set3_undobewellx" value="37"/>
    <string key="set3_undobewelly" value="643"/>    

   
<!-- Titelschriftzug: Position-->
    <string key="set3_title0x" value="8"/>
    <string key="set3_title0y" value="10"/>    
 <!--deutsch-->
    <string key="set3_title2000x" value="8"/>
    <string key="set3_title2000y" value="10"/>    

<!--Musik und Sound: Position der Knoepfe-->
<!--erst Sound dann Musik-->
    <string key="set3_soundbuttonx" value="42"/>
    <string key="set3_soundbuttony" value="758"/>
    <string key="set3_musicbuttonx" value="162"/>
    <string key="set3_musicbuttony" value="758"/>
    
<!--hint offer: position - achtung position ist mittig angegeben -->
    <string key="set3_hintofferx" value="952"/>
    <string key="set3_hintoffery" value="60"/>     
    
<!--Buy Now Button: position-->
    <string key="set3_ordernow0x" value="64"/>
    <string key="set3_ordernow0y" value="582"/> 
    <string key="set3_ordernow2000x" value="64"/>
    <string key="set3_ordernow2000y" value="582"/>         
    
<!--wie wird die animation fuer die selection abgespielt? forward fuer forwaerts , irgendwas anderes fuer hin-zureueck-->
<string key="selection_playmode" value="hinzurueck"/>
<!--wo wird die animation fuer die selection abgespielt? above fuer drueber , sonst drunter-->
<string key="selection_glow_pos" value="below"/>

</stringmap>

<jpgtoalpha16>
    <alpha name="bluestar_set3_alphas.tga" priority="low"/>
    <alpha name="bluestar_set3_A_fonts.tga"/>        
    <alpha name="bluestar_cloud_a.tga"/>    
</jpgtoalpha16>

<alphacollection name="set3_alphacollection" alphares="bluestar_set3_alphas.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <alphacollectionitem   coords="0,0,80,80" name="set3_A_3x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="80,0,160,80"  name="set3_A_6x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="160,0,240,80"  name="set3_A_9x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="240,0,320,80"  name="set3_A_eimer.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="320,0,400,80" name="set3_A_dynamite.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="400,0,480,80"  name="set3_A_hourglass.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="480,0,560,80"  name="set3_ballmask.jpg" priority="high"></alphacollectionitem>   
  <alphacollectionitem   coords="560,0,640,80"  name="set3_A_propeller2.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="640,0,720,80"  name="set3_A_propeller3.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="0,80,80,160"  name="set3_A_propeller0.jpg"></alphacollectionitem> 	 
  <alphacollectionitem   coords="80,80,160,160"  name="set3_A_propeller1.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="160,80,240,160"  name="set3_A_propeller4.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="240,80,320,160"  name="set3_A_magnet.jpg" priority="low"></alphacollectionitem>   
</alphacollection>


<jpgtodib>
	<jpgres name="bluestar_fonts.tga"/>	
	<jpgres name="bluestar_set3_balls.tga"/>	
	<jpgres name="bluestar_set3_background.tga"/>
	<jpgres name="bluestar_set3_glowstill.tga"/>
	<jpgres name="bluestar_set3_glitzern2.tga" blitmode="additive"/>
	<jpgres name="bluestar_set3_particle.tga"/>	
	<jpgres name="bluestar_schriftzug.tga"/>
	<jpgres name="bluestar_cloud.tga" alpha="bluestar_cloud_a.tga"/>
</jpgtodib>



<dibcollection name="set3_ballscollection" dibres="bluestar_set3_balls.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <dibcollectionitem   coords="0,0,80,80" name="set3_yellow.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="80,0,160,80" name="set3_white.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="160,0,240,80" name="set3_twocolorredorange.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="240,0,320,80" name="set3_twocolorgreenyellow.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="320,0,400,80" name="set3_twocolorbluewhite.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="400,0,480,80" name="set3_green.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,80,80,160" name="set3_red.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="80,80,160,160" name="set3_purple.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="160,80,240,160" name="set3_orange.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="240,80,320,160" name="set3_lblue.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="320,80,400,160" name="set3_joker.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="400,80,480,160" name="set3_black.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,160,80,240" name="set3_3x.jpg" alpha="set3_A_3x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="80,160,160,240" name="set3_6x.jpg" alpha="set3_A_6x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="160,160,240,240" name="set3_9x.jpg" alpha="set3_A_9x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="240,160,320,240" name="set3_dynamite.jpg" alpha="set3_A_dynamite.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="320,160,400,240" name="set3_eimer.jpg" alpha="set3_A_eimer.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="400,160,480,240" name="set3_blue.jpg" alpha="set3_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,240,80,320" name="set3_empty.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="80,240,160,320" name="set3_explosion0.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="160,240,240,320" name="set3_explosion1.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="240,240,320,320" name="set3_explosion2.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="320,240,400,320" name="set3_explosion3.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="400,240,480,320" name="set3_explosion4.jpg" priority="low"></dibcollectionitem> 
  
  <dibcollectionitem   coords="0,320,80,400" name="set3_explosion5.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="80,320,160,400" name="set3_explosion6.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="160,320,240,400" name="set3_explosion7.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="240,320,320,400" name="set3_explosion8.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="320,320,400,400" name="set3_explosion9.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="400,320,480,400" name="set3_explosion10.jpg" priority="low"></dibcollectionitem> 

  <dibcollectionitem   coords="0,400,80,480" name="set3_explosion11.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="80,400,160,480" name="set3_explosion12.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="160,400,240,480" name="set3_explosion13.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="240,400,320,480" name="set3_hourglass.jpg" priority="low" alpha="set3_A_hourglass.jpg"></dibcollectionitem>     
  <dibcollectionitem   coords="320,400,400,480" name="set3_propeller0.jpg" priority="low" alpha="set3_A_propeller0.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="400,400,480,480" name="set3_propeller1.jpg" priority="low" alpha="set3_A_propeller1.jpg"></dibcollectionitem>       

  <dibcollectionitem   coords="0,480,80,560" name="set3_propeller2.jpg" priority="low" alpha="set3_A_propeller2.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="80,480,160,560" name="set3_propeller3.jpg" priority="low" alpha="set3_A_propeller3.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="160,480,240,560" name="set3_propeller4.jpg" priority="low" alpha="set3_A_propeller4.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="240,480,320,560" name="set3_magnet.jpg" priority="low" alpha="set3_A_magnet.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="320,480,400,560" name="set3_emptyhigh.jpg" priority="low" ></dibcollectionitem>     
</dibcollection>


<dibcollection name="set3_boardcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="520,125,697,221" name="set3_ordernow0.jpg" priority="low"/> 
<dibcollectionitem   coords="340,125,517,221" name="set3_ordernow2000.jpg" priority="low"/>
<dibcollectionitem   coords="838,128,994,190" name="set3_scorecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="839,285,1037,342" name="set3_scorecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="848,352,959,436" name="set3_previewcaption0.jpg" priority="low"/>
<dibcollectionitem   coords="839,200,990,281" name="set3_previewcaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="523,631,767,689" name="set3_timecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="928,456,1043,513" name="set3_timecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="506,709,591,794" name="set3_soundbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="335,709,418,794" name="set3_soundbutton_disabled.jpg" priority="low"/>
<dibcollectionitem   coords="592,709,677,794" name="set3_musicbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="420,709,505,794" name="set3_musicbutton_disabled.jpg" priority="low"/>
</dibcollection>


<dibcollection name="set3_backgroundcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="19,257,300,360" name="set3_timebewell.jpg"></dibcollectionitem> 
</dibcollection>




<dibcollection name="titlecollection" dibres="bluestar_schriftzug.tga" >
<dibcollectionitem   coords="0,0,287,170" name="set3_title0.jpg" priority="low"/>
<dibcollectionitem   coords="0,170,289,340" name="set3_title2000.jpg" priority="low"/>
</dibcollection>



<animations>
	<transformanimation name="set3_orange_plopping_up.jpg" steps="16" priority="middle" source="set3_orange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_red_plopping_up.jpg" steps="16" priority="middle" source="set3_red.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_green_plopping_up.jpg" steps="16" priority="middle" source="set3_green.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set3_yellow_plopping_up.jpg" steps="16" priority="middle" source="set3_yellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_blue_plopping_up.jpg" steps="16" priority="middle" source="set3_blue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_lblue_plopping_up.jpg" steps="16" priority="middle" source="set3_lblue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_purple_plopping_up.jpg" steps="16" priority="middle" source="set3_purple.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_white_plopping_up.jpg" steps="16" priority="middle" source="set3_white.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_joker_plopping_up.jpg" steps="16" priority="middle" source="set3_joker.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_black_plopping_up.jpg" steps="16" priority="middle" source="set3_black.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set3_eimer_plopping_up.jpg" steps="16" priority="middle" source="set3_eimer.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set3_twocolorbluewhite_plopping_up.jpg" steps="16" priority="middle" source="set3_twocolorbluewhite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_twocolorgreenyellow_plopping_up.jpg" steps="16" priority="middle" source="set3_twocolorgreenyellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set3_twocolorredorange_plopping_up.jpg" steps="16" priority="middle" source="set3_twocolorredorange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>				
	<transformanimation name="set3_glow.jpg" steps="15" priority="middle" source="bluestar_set3_glowstill.tga" startscale="800" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0" blitmode="additive"/>
	<transformanimation name="set3_3x_plopping_up.jpg" steps="16" priority="middle" source="set3_3x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set3_6x_plopping_up.jpg" steps="16" priority="middle" source="set3_6x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set3_9x_plopping_up.jpg" steps="16" priority="middle" source="set3_9x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<transformanimation name="set3_dynamite_plopping_up.jpg" steps="16" priority="low" source="set3_dynamite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>			
	<transformanimation name="set3_propeller_plopping_up.jpg" steps="16" priority="low" source="set3_propeller0.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<transformanimation name="set3_hourglass_plopping_up.jpg" steps="16" priority="low" source="set3_hourglass.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<bmpanimation name="set3_propeller_active.jpg" priority="low" frames="set3_propeller0.jpg,set3_propeller1.jpg,set3_propeller2.jpg,set3_propeller3.jpg,set3_propeller4.jpg"/>
	<bmpanimation name="set3_explosion.jpg" priority="low" frames="set3_explosion0.jpg,set3_explosion1.jpg,set3_explosion2.jpg,set3_explosion3.jpg,set3_explosion4.jpg,set3_explosion5.jpg,set3_explosion6.jpg,set3_explosion7.jpg,set3_explosion8.jpg,set3_explosion9.jpg,set3_explosion10.jpg,set3_explosion11.jpg,set3_explosion12.jpg,set3_explosion13.jpg"/>
        <transformanimation name="set3_sfx0part1" priority="low" source="bluestar_set3_glitzern2.tga" startscale="231" startrotation="0" endscale="1000" endrotation="83" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>
        <transformanimation name="set3_sfx0part2" priority="low" source="bluestar_set3_glitzern2.tga" startscale="1000" startrotation="83" endscale="231" endrotation="166" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>    
        <transformanimation name="set3_particleanim" priority="middle" source="bluestar_set3_particle.tga" startscale="1000" startrotation="0" endscale="1000" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="-950" steps="10" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>    
        <transformanimation name="cloud_plopping_up.jpg" steps="10" priority="low" source="bluestar_cloud.tga" startscale="890" endscale="600" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
</animations>


<fontres name="set3_lcdfont" dibres="bluestar_fonts.tga" alphares="bluestar_set3_A_fonts.tga" priority="high">
<!--IMPORTANT: a space must be represented as _ in the script-->
  <fontchar   coords="0,0,37,50" name="0"></fontchar> 
  <fontchar   coords="36,0,58,50" name="1"></fontchar> 
  <fontchar   coords="58,0,91,50" name="2"></fontchar> 
  <fontchar   coords="92,0,125,50" name="3"></fontchar> 
  <fontchar   coords="126,0,161,50" name="4"></fontchar>   
  <fontchar   coords="161,0,195,50" name="5"></fontchar> 
  <fontchar   coords="195,0,229,50" name="6"></fontchar> 
  <fontchar   coords="229,0,260,50" name="7"></fontchar> 
  <fontchar   coords="261,0,294,50" name="8"></fontchar> 
  <fontchar   coords="293,0,328,50" name="9"></fontchar> 
  <fontchar   coords="329,0,349,50" name=":"></fontchar> 
  <fontchar   coords="351,0,379,50" name="x"></fontchar> 
  <fontchar   coords="388,4,413,49" name=" "></fontchar>  
</fontres>


<aliases>
	<alias source="bluestar_set3_background.tga" altname="set3_background.jpg"/>
	<alias source="set3_lcdfont" altname="set3_combofont"/>	
</aliases>

</fscript>