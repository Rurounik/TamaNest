-- Run inside BEGIN / ROLLBACK. No user data. Arbitrary non-game records.
do $check$
declare
 a uuid:=gen_random_uuid(); b uuid:=gen_random_uuid(); c uuid:=gen_random_uuid();
 g text:=replace(gen_random_uuid()::text,'-',''); i int; f jsonb;
begin
 if has_function_privilege('anon','public.tn83_wire(text,uuid,text,text)','EXECUTE')
   or has_function_privilege('authenticated','public.tn83_wire(text,uuid,text,text)','EXECUTE')
   or has_schema_privilege('anon','tn83','USAGE')
   or has_table_privilege('authenticated','tn83.room','SELECT') then raise exception 'grant'; end if;
 assert public.tn83_wire('H',a,'D052714',g)->>'paired'='false';
 assert public.tn83_wire('H',b,'D052714',g)->>'err'='T';
 assert public.tn83_wire('J',b,'P052714',g)->>'err'='N';
 assert public.tn83_wire('J',b,'D052714',g)->>'paired'='true';
 assert public.tn83_wire('J',c,'D052714',g)->>'err'='N';
 assert public.tn83_wire('?',c,'',g)->>'err'='X';
 assert public.tn83_wire('B',b,'',g)->>'first'='true';
 assert public.tn83_wire('B',a,'',g)->>'first'='false';
 assert public.tn83_wire('F',a,repeat('0',32),g)->>'err'='E';
 for i in 0..3 loop
   f:=public.tn83_wire('F',case i%2 when 0 then b else a end,'4447434c0'||i||repeat('0',22),g);
   assert jsonb_array_length(f->'frames')=i+1;
   assert public.tn83_wire('F',case i%2 when 0 then b else a end,f->'frames'->>i,g)->>'err'='E';
 end loop;
 assert public.tn83_wire('A',a,'',g)->>'err'='E';
 assert public.tn83_wire('A',b,'',g)->>'done'='true';
 assert public.tn83_wire('X',b,'',g)->>'err'='X';
 assert public.tn83_wire('?',a,'',g)->>'done'='true';
 update tn83.room set expires=clock_timestamp() where owner=a;
 assert public.tn83_wire('?',a,'',g)->>'err'='X';
 assert public.tn83_wire('H',c,'P052714',g)->>'paired'='false';
 assert public.tn83_wire('X',c,'',g)->>'err'='X';
 assert public.tn83_wire('?',c,'',g)->>'err'='X';
 for i in 1..19 loop f:=public.tn83_wire('J',b,'P052714',g);end loop;
 assert f->>'err'='L';
end $check$;
