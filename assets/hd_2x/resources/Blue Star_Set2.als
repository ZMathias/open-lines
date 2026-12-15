<?xml version="1.0" ?>
<!DOCTYPE fscript SYSTEM "finity.dtd"> 
<fscript>

<!--resource script for Arcade Lines-->
<!--Blue Star Set 2-->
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
    <string key="set2_size" value="57"/>

 
<!-- Spielsteine: Offsets von der Ballmitte aus gesehen, die ein Spezialeffekt am Ball (z.b. Glitzereffekt) hat-->
    <string key="set2_ballsfx1offsetx" value="-4"/>
    <string key="set2_ballsfx1offsety" value="-4"/>    
   

<!-- Spielfeldposition -->
    <string key="set2_boardx" value="242"/>
    <string key="set2_boardy" value="85"/>
    
<!-- Vorschau: Position der Baelle -->
    <string key="set2_previewx" value="838"/>
    <string key="set2_previewy" value="140"/>

    <string key="set2_previewgap" value="7"/>



<!-- Vorschau: Position der Beschriftung-->
    <string key="set2_previewcaption0x" value="790"/>
    <string key="set2_previewcaption0y" value="28"/>    
    <string key="set2_previewcaption2000x" value="780"/>
    <string key="set2_previewcaption2000y" value="18"/>   



<!-- Punkteanzeige: Position der Zahlen -->
    <string key="set2_scorex" value="111"/>
    <string key="set2_scorey" value="222"/>



<!-- Punkteanzeige: Postion der Beschriftung -->
    <string key="set2_scorecaption0x" value="54"/>
    <string key="set2_scorecaption0y" value="145"/>    
    <string key="set2_scorecaption2000x" value="42"/>
    <string key="set2_scorecaption2000y" value="145"/>    


<!-- Zeitanzeige: Position der Zahlen-->
    <string key="set2_timex" value="111"/>
    <string key="set2_timey" value="342"/> 

    
<!-- Zeitanzeige: Position der Beschriftung-->  
    <string key="set2_timecaption0x" value="20"/>
    <string key="set2_timecaption0y" value="265"/>    
    <string key="set2_timecaption2000x" value="70"/>
    <string key="set2_timecaption2000y" value="265"/>  

 
<!-- Zeitanzeige: Position fuer den Bewellrand -->
    <string key="set2_timebewellx" value="15"/>
    <string key="set2_timebewelly" value="306"/> 


<!-- Titelschriftzug: Position-->
    <string key="set2_title0x" value="5"/>
    <string key="set2_title0y" value="7"/>    
 <!--deutsch-->
    <string key="set2_title2000x" value="5"/>
    <string key="set2_title2000y" value="7"/>    
    
    
<!--Musik und Sound: Position der Knoepfe-->
<!--erst Sound dann Musik-->
    <string key="set2_soundbuttonx" value="50"/>
    <string key="set2_soundbuttony" value="555"/>
    <string key="set2_musicbuttonx" value="135"/>
    <string key="set2_musicbuttony" value="555"/>


<!--hint offer: position - achtung position ist mittig angegeben -->
    <string key="set2_hintofferx" value="667"/>
    <string key="set2_hintoffery" value="42"/> 
    
    
<!--Buy Now Button: position-->
    <string key="set2_ordernow0x" value="30"/>
    <string key="set2_ordernow0y" value="431"/> 
    <string key="set2_ordernow2000x" value="30"/>
    <string key="set2_ordernow2000y" value="431"/>     
        
   
<!--wie wird die animation fuer die selection abgespielt? forward fuer forwaerts , irgendwas anderes fuer hin-zureueck-->
<string key="selection_playmode" value="hinzurueck"/>
<!--wo wird die animation fuer die selection abgespielt? above fuer drueber , sonst drunter-->
<string key="selection_glow_pos" value="below"/>

</stringmap>

<jpgtoalpha16>
	<alpha name="bluestar_set2_alphas.tga" priority="low"/>
	<alpha name="bluestar_set3_A_fonts.tga"/>        
        <alpha name="bluestar_cloud_a.tga"/>  	
</jpgtoalpha16>

<alphacollection name="set2_alphacollection" alphares="bluestar_set2_alphas.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <alphacollectionitem   coords="0,0,57,57" name="set2_A_3x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="57,0,114,57"  name="set2_A_6x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="114,0,171,57"  name="set2_A_9x.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="171,0,228,57"  name="set2_A_eimer.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="228,0,285,57" name="set2_A_dynamite.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="285,0,342,57"  name="set2_A_hourglass.jpg"></alphacollectionitem> 
  <alphacollectionitem   coords="342,0,399,57"  name="set2_ballmask.jpg" priority="high"></alphacollectionitem>   
  <alphacollectionitem   coords="399,0,456,57"  name="set2_A_propeller2.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="456,0,513,57"  name="set2_A_propeller3.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="0,57,57,114"  name="set2_A_propeller0.jpg"></alphacollectionitem> 	 
  <alphacollectionitem   coords="57,57,114,114"  name="set2_A_propeller1.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="114,57,171,114"  name="set2_A_propeller4.jpg" priority="low"></alphacollectionitem>   
  <alphacollectionitem   coords="171,57,228,114"  name="set2_A_magnet.jpg" priority="low"></alphacollectionitem>   
</alphacollection>
    

<jpgtodib>
	<jpgres name="bluestar_fonts.tga"/>	
	<jpgres name="bluestar_set2_balls.tga"/>		
	<jpgres name="bluestar_set3_background.tga"/>
	<jpgres name="bluestar_set2_glowstill.tga"/>
	<jpgres name="bluestar_set2_glitzern2.tga" blitmode="additive"/>
	<jpgres name="bluestar_set3_particle.tga"/>	
	<jpgres name="bluestar_schriftzug.tga"/>
	<jpgres name="bluestar_cloud.tga" alpha="bluestar_cloud_a.tga"/>
</jpgtodib>




<dibcollection name="set2_ballscollection" dibres="bluestar_set2_balls.tga" >
<!--IMPORTANT: a space must be represented as _ in the script-->
  <dibcollectionitem   coords="0,0,57,57" name="set2_yellow.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="57,0,114,57" name="set2_white.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="114,0,171,57" name="set2_twocolorredorange.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="171,0,228,57" name="set2_twocolorgreenyellow.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="228,0,285,57" name="set2_twocolorbluewhite.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="285,0,342,57" name="set2_green.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,57,57,114" name="set2_red.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="57,57,114,114" name="set2_purple.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="114,57,171,114" name="set2_orange.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="171,57,228,114" name="set2_lblue.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="228,57,285,114" name="set2_joker.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="285,57,342,114" name="set2_black.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,114,57,171" name="set2_3x.jpg" alpha="set2_A_3x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="57,114,114,171" name="set2_6x.jpg" alpha="set2_A_6x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="114,114,171,171" name="set2_9x.jpg" alpha="set2_A_9x.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="171,114,228,171" name="set2_dynamite.jpg" alpha="set2_A_dynamite.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="228,114,285,171" name="set2_eimer.jpg" alpha="set2_A_eimer.jpg"></dibcollectionitem> 
  <dibcollectionitem   coords="285,114,342,171" name="set2_blue.jpg" alpha="set2_ballmask.jpg"></dibcollectionitem> 

  <dibcollectionitem   coords="0,171,57,228" name="set2_empty.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="57,171,114,228" name="set2_explosion0.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="114,171,171,228" name="set2_explosion1.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="171,171,228,228" name="set2_explosion2.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="228,171,285,228" name="set2_explosion3.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="285,171,342,228" name="set2_explosion4.jpg" priority="low"></dibcollectionitem> 
  
  <dibcollectionitem   coords="0,228,57,285" name="set2_explosion5.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="57,228,114,285" name="set2_explosion6.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="114,228,171,285" name="set2_explosion7.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="171,228,228,285" name="set2_explosion8.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="228,228,285,285" name="set2_explosion9.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="285,228,342,285" name="set2_explosion10.jpg" priority="low"></dibcollectionitem> 

  <dibcollectionitem   coords="0,285,57,342" name="set2_explosion11.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="57,285,114,342" name="set2_explosion12.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="114,285,171,342" name="set2_explosion13.jpg" priority="low"></dibcollectionitem> 
  <dibcollectionitem   coords="171,285,228,342" name="set2_hourglass.jpg" priority="low" alpha="set2_A_hourglass.jpg"></dibcollectionitem>     
  <dibcollectionitem   coords="228,285,285,342" name="set2_propeller0.jpg" priority="low" alpha="set2_A_propeller0.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="285,285,342,342" name="set2_propeller1.jpg" priority="low" alpha="set2_A_propeller1.jpg"></dibcollectionitem>       

  <dibcollectionitem   coords="0,342,57,399" name="set2_propeller2.jpg" priority="low" alpha="set2_A_propeller2.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="57,342,114,399" name="set2_propeller3.jpg" priority="low" alpha="set2_A_propeller3.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="114,342,171,399" name="set2_propeller4.jpg" priority="low" alpha="set2_A_propeller4.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="171,342,228,399" name="set2_magnet.jpg" priority="low" alpha="set2_A_magnet.jpg"></dibcollectionitem>       
  <dibcollectionitem   coords="228,342,285,399" name="set2_emptyhigh.jpg" priority="low"></dibcollectionitem>    
  
 </dibcollection>

<dibcollection name="set3_backgroundcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="19,257,300,360" name="set3_timebewell.jpg"></dibcollectionitem> 
</dibcollection>


<transformeddib>
<transformedres name="set2_background.jpg" source="bluestar_set3_background.tga" scale="717" rotation="0"  hue="0" saturation="0" value="0" red="0" green="0" blue="0" priority="low"/>
</transformeddib>


<dibcollection name="set2_boardcollection" dibres="bluestar_set3_background.tga" >
<dibcollectionitem   coords="520,125,697,221" name="set2_ordernow0.jpg" priority="low"/> 
<dibcollectionitem   coords="340,125,517,221" name="set2_ordernow2000.jpg" priority="low"/>
<dibcollectionitem   coords="880,518,963,579" name="set2_previewcaption0.jpg" priority="low"/>
<dibcollectionitem   coords="519,532,629,591" name="set2_previewcaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="343,432,455,475" name="set2_scorecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="473,432,615,473" name="set2_scorecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="342,481,516,523" name="set2_timecaption0.jpg" priority="low"/>
<dibcollectionitem   coords="534,479,619,522" name="set2_timecaption2000.jpg" priority="low"/>
<dibcollectionitem   coords="714,385,773,445" name="set2_soundbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="653,385,713,445" name="set2_soundbutton_disabled.jpg" priority="low"/>
<dibcollectionitem   coords="775,385,834,445" name="set2_musicbutton_enabled.jpg" priority="low"/>
<dibcollectionitem   coords="969,385,1028,445" name="set2_musicbutton_disabled.jpg" priority="low"/>
</dibcollection>

<transformeddib>
<transformedres name="set2_timebewell.jpg" source="set3_timebewell.jpg" scale="717" rotation="0"  hue="0" saturation="0" value="0" red="0" green="0" blue="0" priority="low"/>
</transformeddib>



<dibcollection name="titlecollection" dibres="bluestar_schriftzug.tga" >
<dibcollectionitem   coords="317,8,521,125" name="set2_title0.jpg" priority="low"/>
<dibcollectionitem   coords="317,137,521,254" name="set2_title2000.jpg" priority="low"/>
</dibcollection>



<animations>
	<transformanimation name="set2_orange_plopping_up.jpg" steps="16" priority="middle" source="set2_orange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_red_plopping_up.jpg" steps="16" priority="middle" source="set2_red.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_green_plopping_up.jpg" steps="16" priority="middle" source="set2_green.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set2_yellow_plopping_up.jpg" steps="16" priority="middle" source="set2_yellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_blue_plopping_up.jpg" steps="16" priority="middle" source="set2_blue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_lblue_plopping_up.jpg" steps="16" priority="middle" source="set2_lblue.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_purple_plopping_up.jpg" steps="16" priority="middle" source="set2_purple.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_white_plopping_up.jpg" steps="16" priority="middle" source="set2_white.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_joker_plopping_up.jpg" steps="16" priority="middle" source="set2_joker.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_black_plopping_up.jpg" steps="16" priority="middle" source="set2_black.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set2_eimer_plopping_up.jpg" steps="16" priority="middle" source="set2_eimer.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>	
	<transformanimation name="set2_twocolorbluewhite_plopping_up.jpg" steps="16" priority="middle" source="set2_twocolorbluewhite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_twocolorgreenyellow_plopping_up.jpg" steps="16" priority="middle" source="set2_twocolorgreenyellow.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>
	<transformanimation name="set2_twocolorredorange_plopping_up.jpg" steps="16" priority="middle" source="set2_twocolorredorange.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>				
	<transformanimation name="set2_glow.jpg" steps="15" priority="middle" source="bluestar_set2_glowstill.tga" startscale="800" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0" blitmode="additive"/>
	<transformanimation name="set2_3x_plopping_up.jpg" steps="16" priority="middle" source="set2_3x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set2_6x_plopping_up.jpg" steps="16" priority="middle" source="set2_6x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>		
	<transformanimation name="set2_9x_plopping_up.jpg" steps="16" priority="middle" source="set2_9x.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<transformanimation name="set2_dynamite_plopping_up.jpg" steps="16" priority="low" source="set2_dynamite.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>			
	<transformanimation name="set2_propeller_plopping_up.jpg" steps="16" priority="low" source="set2_propeller0.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	<transformanimation name="set2_hourglass_plopping_up.jpg" steps="16" priority="low" source="set2_hourglass.jpg" startscale="100" endscale="1000" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					
	
	<bmpanimation name="set2_propeller_active.jpg" priority="low" frames="set2_propeller0.jpg,set2_propeller1.jpg,set2_propeller2.jpg,set2_propeller3.jpg,set2_propeller4.jpg"/>
	<bmpanimation name="set2_explosion.jpg" priority="low" frames="set2_explosion0.jpg,set2_explosion1.jpg,set2_explosion2.jpg,set2_explosion2.jpg,set2_explosion4.jpg,set2_explosion5.jpg,set2_explosion6.jpg,set2_explosion7.jpg,set2_explosion8.jpg,set2_explosion9.jpg,set2_explosion10.jpg,set2_explosion11.jpg,set2_explosion12.jpg,set2_explosion13.jpg"/>

        <transformanimation name="set2_sfx0part1" priority="low" source="bluestar_set2_glitzern2.tga" startscale="231" startrotation="0" endscale="1000" endrotation="83" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>
        <transformanimation name="set2_sfx0part2" priority="low" source="bluestar_set2_glitzern2.tga" startscale="1000" startrotation="83" endscale="231" endrotation="166" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" steps="12" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>    
        <transformanimation name="set2_particleanim" priority="middle" source="bluestar_set3_particle.tga" startscale="1000" startrotation="0" endscale="1000" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="-950" steps="5" startred="0" startgreen="0" startblue="0" endred="0" endgreen="0" endblue="0" blitmode ="additive"></transformanimation>    
	<transformanimation name="cloud_plopping_up.jpg" steps="10" priority="low" source="bluestar_cloud.tga" startscale="600" endscale="400" startrotation="0" endrotation="0" starthue="0" endhue="0" startsaturation="0" endsaturation="0" startvalue="0" endvalue="0" startred="0" endred="0" startgreen="0" endgreen="0" startblue="0" endblue="0"/>					          
</animations>



<fontres name="set2_lcdfont" dibres="bluestar_fonts.tga" alphares="bluestar_set3_A_fonts.tga" priority="high">
<!--IMPORTANT: a space must be represented as _ in the script-->
  <fontchar   coords="0,50,26,85" name="0"></fontchar> 
  <fontchar   coords="26,50,41,85" name="1"></fontchar> 
  <fontchar   coords="42,50,65,85" name="2"></fontchar> 
  <fontchar   coords="66,50,89,85" name="3"></fontchar> 
  <fontchar   coords="91,50,115,85" name="4"></fontchar>   
  <fontchar   coords="116,50,140,85" name="5"></fontchar> 
  <fontchar   coords="141,50,165,85" name="6"></fontchar> 
  <fontchar   coords="166,50,187,85" name="7"></fontchar> 
  <fontchar   coords="187,50,210,85" name="8"></fontchar> 
  <fontchar   coords="211,50,235,85" name="9"></fontchar> 
  <fontchar   coords="238,50,250,85" name=":"></fontchar> 
  <fontchar   coords="251,50,271,85" name="x"></fontchar> 
  <fontchar   coords="397,51,415,83" name=" "></fontchar>
</fontres>



<aliases>
	<alias source="bluestar_set3_background.tga" altname="set3_background.jpg"/>
	<alias source="set2_lcdfont" altname="set2_combofont"/>	
</aliases>

</fscript>